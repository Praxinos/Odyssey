// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <ULIS>
#include <blend2d.h>

class FOdysseyVectorVertex;
class FOdysseyVectorSegment;
class FOdysseyVectorSection;
class FOdysseyVectorPath;
class FOdysseyVectorObject;
class FOdysseyVectorVertexIntersection;
struct FSectionLinkInfo;

/** A class that contains an ordered and contiguous chain of segments and vertices
 *  (a FOdysseyVectorPath can have multiple sub-paths, i.e multiple chains).
*/
class ODYSSEYVECTOR_API FOdysseyVectorChain
{
    public:
        ~FOdysseyVectorChain();
         FOdysseyVectorChain( FOdysseyVectorPath* iPath
                            , FOdysseyVectorVertex* iInitiatorVertex );

        friend class FOdysseyVectorPath;
        friend class FOdysseyVectorGroupPaint;

        TArray<FOdysseyVectorVertex*>& GetVertexArray();
        TArray<FOdysseyVectorSegment*>& GetSegmentArray();
        FOdysseyVectorPath* GetPath();

        void IterateSegments( TFunction<bool( FOdysseyVectorVertex*, FOdysseyVectorSegment*)> iCallback );
        void IterateSections( TFunction<bool( FOdysseyVectorVertex*, FOdysseyVectorSection*)> iCallback );
        static void ExtendErasedSection( FOdysseyVectorPath* iPath, FSectionLinkInfo* iLastSectionInfo );

    private :
        bool PickSection( FOdysseyVectorSection* iSection, const BLImageData& iMaskData );
        //bool PickSections( TArray<FOdysseyVectorSection*>& oPickedSectionArray );

        void GetSections( FOdysseyVectorVertex* iVertex
                        , FOdysseyVectorPath* iPath
                        , TArray<FOdysseyVectorSection*>& oSectionArray );
        void GetSections( FOdysseyVectorVertexIntersection* iIntersectionVertex
                        , FOdysseyVectorSegment* iSegment
                        , TArray<FOdysseyVectorSection*>& oSectionArray );

    private :
        FOdysseyVectorPath* mPath;
        TArray<FOdysseyVectorVertex*> mVertexArray;
        TArray<FOdysseyVectorSegment*> mSegmentArray;
        double mLength;
        FBox2D mBBox = FBox2D( ForceInit );
};
