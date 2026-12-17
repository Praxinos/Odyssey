// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorStrokeSnapping.h"

#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorGuideTree.h"
#include "OdysseyPainterEditorSettings.h"
#include "OdysseyPainterEditorSource.h"
#include "OdysseyPainterEditorViewportTab.h"
#include "SOdysseyViewport.h"

void FOdysseyPainterEditorStrokeSnapping::Begin(const FOdysseyPainterEditor& InEditor)
{
    End();

    const UOdysseyPainterEditorGuideTree* Tree = InEditor.GetGuideTree();
    const TSharedPtr<FOdysseyPainterEditorSource> Source = InEditor.GetSource();
    const int32 Frame = InEditor.GetDisplayedFrame();
    const double Zoom = GetViewportZoom(InEditor);
    if (!InEditor.IsGuideSnappingEnabled() || !Tree || !Source.IsValid() || Frame == INDEX_NONE || Zoom <= UE_SMALL_NUMBER)
        return;

    const UOdysseyPainterEditorSettings* Settings = GetDefault<UOdysseyPainterEditorSettings>();
    mFrame = Frame;
    mTextureSize = FVector2D(Source->Width(), Source->Height());
    mSnappingDistance = Settings->GuideSnappingDistance / Zoom;
    mDeadZone = Settings->GuideSnappingDeadZone / Zoom;
    // Snapping only follows what the user sees.
    TArray<UOdysseyPainterEditorGuide*> VisibleGuides;
    Tree->GetVisibleGuides(VisibleGuides);
    for (const UOdysseyPainterEditorGuide* Guide : VisibleGuides)
    {

        switch (Guide->Snapping)
        {
            case EOdysseyPainterEditorGuideSnapping::Absolute:
                Guide->GetPaths(mFrame, mTextureSize, mAbsolutePaths);
                break;
            case EOdysseyPainterEditorGuideSnapping::Relative:
                mRelativeGuides.Add(Guide);
                break;
            case EOdysseyPainterEditorGuideSnapping::Off:
                break;
        }
    }

    if (!mAbsolutePaths.IsEmpty() || !mRelativeGuides.IsEmpty())
        mState = EStrokeState::Choosing;
}

void FOdysseyPainterEditorStrokeSnapping::Apply(TConstArrayView<FOdysseyPoint> InPoints, TArray<FOdysseyPoint>& OutPoints)
{
    for (const FOdysseyPoint& Point : InPoints)
    {
        if (mState != EStrokeState::Choosing)
        {
            AddPoint(Point, OutPoints);
            continue;
        }

        mHeldPoints.Add(Point);
        ChoosePath();
        if (mState != EStrokeState::Choosing)
            ReleaseHeldPoints(OutPoints);
    }
}

void FOdysseyPainterEditorStrokeSnapping::Flush(TArray<FOdysseyPoint>& OutPoints)
{
    if (mState != EStrokeState::Choosing)
        return;

    mState = EStrokeState::Free;
    ReleaseHeldPoints(OutPoints);
}

void FOdysseyPainterEditorStrokeSnapping::End()
{
    mState = EStrokeState::Free;
    mFrame = INDEX_NONE;
    mAbsolutePaths.Reset();
    mRelativeGuides.Reset();
    mHeldPoints.Reset();
    mSnapper.Reset();
}

void FOdysseyPainterEditorStrokeSnapping::ChoosePath()
{
    const FVector2D Start(mHeldPoints[0]);
    if (mHeldPoints.Num() == 1)
    {
        // A guide in Absolute snapping is chosen from the first point alone, without waiting for the dead zone.
        if (const FOdysseyPainterEditorGuidePath* AbsolutePath = FindAbsolutePath(Start))
        {
            Follow(*AbsolutePath);
            return;
        }
        if (mRelativeGuides.IsEmpty())
        {
            mState = EStrokeState::Free;
            return;
        }
    }

    const FVector2D Offset = FVector2D(mHeldPoints.Last()) - Start;
    if (Offset.SizeSquared() < FMath::Square(mDeadZone))
        return;

    const TOptional<FOdysseyPainterEditorGuidePath> RelativePath = FindRelativePath(Start, Offset.GetSafeNormal());
    if (RelativePath.IsSet())
        Follow(RelativePath.GetValue());
    else
        mState = EStrokeState::Free;
}

const FOdysseyPainterEditorGuidePath* FOdysseyPainterEditorStrokeSnapping::FindAbsolutePath(const FVector2D& InStart) const
{
    const FOdysseyPainterEditorGuidePath* ClosestPath = nullptr;
    double ClosestSquaredDistance = FMath::Square(mSnappingDistance);
    for (const FOdysseyPainterEditorGuidePath& Path : mAbsolutePaths)
    {
        double SquaredDistance = 0.0;
        Path.FindClosestDistance(InStart, SquaredDistance);
        if (SquaredDistance <= ClosestSquaredDistance)
        {
            ClosestSquaredDistance = SquaredDistance;
            ClosestPath = &Path;
        }
    }
    return ClosestPath;
}

TOptional<FOdysseyPainterEditorGuidePath> FOdysseyPainterEditorStrokeSnapping::FindRelativePath(const FVector2D& InStart, const FVector2D& InDirection) const
{
    TArray<FOdysseyPainterEditorGuidePath> Paths;
    for (const UOdysseyPainterEditorGuide* Guide : mRelativeGuides)
        Guide->GetRelativePaths(mFrame, mTextureSize, InStart, Paths);

    int32 BestIndex = INDEX_NONE;
    double BestAlignment = -1.0;
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        const FOdysseyPainterEditorGuidePath& Path = Paths[Index];
        double SquaredDistance = 0.0;
        const double Distance = Path.FindClosestDistance(InStart, SquaredDistance);
        // A path can be followed both ways: only the angle between the directions counts.
        const double Alignment = FMath::Abs(FVector2D::DotProduct(Path.GetDirectionAt(Distance), InDirection));
        if (Alignment > BestAlignment)
        {
            BestAlignment = Alignment;
            BestIndex = Index;
        }
    }

    if (BestIndex == INDEX_NONE)
        return TOptional<FOdysseyPainterEditorGuidePath>();
    return Paths[BestIndex];
}

void FOdysseyPainterEditorStrokeSnapping::Follow(const FOdysseyPainterEditorGuidePath& InPath)
{
    mSnapper.Emplace(InPath);
    mState = EStrokeState::Following;
}

void FOdysseyPainterEditorStrokeSnapping::AddPoint(const FOdysseyPoint& InPoint, TArray<FOdysseyPoint>& OutPoints)
{
    if (mState == EStrokeState::Following)
        mSnapper->SnapTo(InPoint, OutPoints);
    else
        OutPoints.Add(InPoint);
}

void FOdysseyPainterEditorStrokeSnapping::ReleaseHeldPoints(TArray<FOdysseyPoint>& OutPoints)
{
    for (const FOdysseyPoint& Point : mHeldPoints)
        AddPoint(Point, OutPoints);
    mHeldPoints.Reset();
}

double FOdysseyPainterEditorStrokeSnapping::GetViewportZoom(const FOdysseyPainterEditor& InEditor)
{
    const TSharedPtr<FOdysseyPainterEditorViewportTab> ViewportTab = InEditor.FindTab<FOdysseyPainterEditorViewportTab>();
    if (!ViewportTab.IsValid())
        return 0.0;
    const TSharedPtr<SOdysseyViewport> Viewport = ViewportTab->GetViewport();
    if (!Viewport.IsValid())
        return 0.0;
    return Viewport->GetZoom();
}
