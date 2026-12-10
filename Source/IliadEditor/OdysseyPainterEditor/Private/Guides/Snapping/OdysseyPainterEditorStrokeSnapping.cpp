// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorStrokeSnapping.h"

#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorAbsoluteGuideSnapper.h"
#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorGuideCollection.h"
#include "OdysseyPainterEditorSource.h"

FOdysseyPainterEditorStrokeSnapping::FOdysseyPainterEditorStrokeSnapping()
{
}

FOdysseyPainterEditorStrokeSnapping::~FOdysseyPainterEditorStrokeSnapping()
{
}

void FOdysseyPainterEditorStrokeSnapping::Begin(const FOdysseyPainterEditor& InEditor)
{
    End();

    const UOdysseyPainterEditorGuideCollection* Collection = InEditor.GetGuideCollection();
    const TSharedPtr<FOdysseyPainterEditorSource> Source = InEditor.GetSource();
    const int32 Frame = InEditor.GetDisplayedFrame();
    if (InEditor.GetGuideSnapping() == EOdysseyPainterEditorGuideSnapping::Off || !Collection || !Source.IsValid() || Frame == INDEX_NONE)
        return;

    const FVector2D TextureSize(Source->Width(), Source->Height());
    for (const UOdysseyPainterEditorGuide* Guide : Collection->Guides)
    {
        // Snapping only follows what the user sees. Locked guides still snap: the lock only protects them from edits.
        if (Guide && Guide->bVisible)
            Guide->GetPaths(Frame, TextureSize, mPaths);
    }
    mMode = InEditor.GetGuideSnapping();
}

void FOdysseyPainterEditorStrokeSnapping::Apply(TConstArrayView<FOdysseyPoint> InPoints, TArray<FOdysseyPoint>& OutPoints)
{
    if (mMode == EOdysseyPainterEditorGuideSnapping::Off || mPaths.IsEmpty())
    {
        OutPoints.Append(InPoints.GetData(), InPoints.Num());
        return;
    }

    for (const FOdysseyPoint& Point : InPoints)
    {
        if (!mSnapper.IsValid())
            mSnapper = CreateSnapper(Point);
        mSnapper->SnapTo(Point, OutPoints);
    }
}

void FOdysseyPainterEditorStrokeSnapping::End()
{
    mMode = EOdysseyPainterEditorGuideSnapping::Off;
    mPaths.Reset();
    mSnapper.Reset();
}

TUniquePtr<FOdysseyPainterEditorGuideSnapper> FOdysseyPainterEditorStrokeSnapping::CreateSnapper(const FOdysseyPoint& InFirstPoint) const
{
    int32 ClosestPathIndex = 0;
    double ClosestSquaredDistance = TNumericLimits<double>::Max();
    for (int32 PathIndex = 0; PathIndex < mPaths.Num(); ++PathIndex)
    {
        double SquaredDistance = 0.0;
        mPaths[PathIndex].FindClosestDistance(FVector2D(InFirstPoint), SquaredDistance);
        if (SquaredDistance < ClosestSquaredDistance)
        {
            ClosestSquaredDistance = SquaredDistance;
            ClosestPathIndex = PathIndex;
        }
    }

    // Each mode creates its snapper here. A relative mode will ask the closest guide's type for its own snapper.
    switch (mMode)
    {
        case EOdysseyPainterEditorGuideSnapping::Absolute:
            return MakeUnique<FOdysseyPainterEditorAbsoluteGuideSnapper>(mPaths[ClosestPathIndex]);
        case EOdysseyPainterEditorGuideSnapping::Off:
            break;
    }
    checkNoEntry();
    return nullptr;
}
