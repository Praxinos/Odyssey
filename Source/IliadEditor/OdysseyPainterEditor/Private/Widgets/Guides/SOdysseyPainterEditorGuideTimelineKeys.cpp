// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "SOdysseyPainterEditorGuideTimelineKeys.h"

#include "Framework/Application/SlateApplication.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Rendering/DrawElements.h"
#include "ScopedTransaction.h"
#include "Styling/CoreStyle.h"

#include "OdysseyPainterEditorAnimationTimelinePosition.h"
#include "OdysseyPainterEditorGuideTree.h"

#define LOCTEXT_NAMESPACE "PainterEditorGuideTimelineKeys"

SOdysseyPainterEditorGuideTimelineKeys::SOdysseyPainterEditorGuideTimelineKeys()
{
}

SOdysseyPainterEditorGuideTimelineKeys::~SOdysseyPainterEditorGuideTimelineKeys()
{
}

void SOdysseyPainterEditorGuideTimelineKeys::Construct(const FArguments& InArgs)
{
    mGuideTree = InArgs._GuideTree;
    mTimelinePosition = InArgs._TimelinePosition;
    mCurrentFrame = InArgs._CurrentFrame;
    mRowHeight = InArgs._RowHeight;
    mOnFrameRequested = InArgs._OnFrameRequested;
}

FVector2D SOdysseyPainterEditorGuideTimelineKeys::ComputeDesiredSize(float InLayoutScaleMultiplier) const
{
    const UOdysseyPainterEditorGuideTree* Tree = mGuideTree.Get();
    TArray<FOdysseyPainterEditorGuideTreeRow> Rows;
    if (Tree)
        Tree->GetExpandedRows(Rows);
    return FVector2D(0.0f, Rows.Num() * mRowHeight);
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------------------------ Painting

int32 SOdysseyPainterEditorGuideTimelineKeys::OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const
{
    const UOdysseyPainterEditorGuideTree* Tree = mGuideTree.Get();
    if (!Tree || !mTimelinePosition.IsValid())
        return InLayerId;

    TArray<FOdysseyPainterEditorGuideTreeRow> Rows;
    Tree->GetExpandedRows(Rows);
    for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
        PaintLane(*Rows[RowIndex].Guide, RowIndex, InAllottedGeometry, OutDrawElements, InLayerId);

    return InLayerId + 4;
}

void SOdysseyPainterEditorGuideTimelineKeys::PaintLane(const UOdysseyPainterEditorGuide& InGuide, int32 InRowIndex, const FGeometry& InAllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 InLayerId) const
{
    const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
    const float Width = InAllottedGeometry.GetLocalSize().X;
    const float RowTop = InRowIndex * mRowHeight;
    const float CenterY = RowTop + mRowHeight * 0.5f;

    if (InRowIndex % 2 == 1)
    {
        FSlateDrawElement::MakeBox(OutDrawElements, InLayerId,
            InAllottedGeometry.ToPaintGeometry(FVector2D(Width, mRowHeight), FSlateLayoutTransform(FVector2D(0.0f, RowTop))),
            WhiteBrush, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.03f));
    }

    FLinearColor Color = InGuide.Color;
    Color.A = 1.0f;

    TArray<FOdysseyPainterEditorGuideKeyTime> KeyTimes;
    InGuide.GetKeyTimes(KeyTimes);

    // Spans between consecutive keys: a line when the guide moves, a bar when it holds.
    for (int32 KeyIndex = 0; KeyIndex + 1 < KeyTimes.Num(); ++KeyIndex)
    {
        const float StartX = FrameToLocalX(KeyTimes[KeyIndex].Frame);
        const float EndX = FrameToLocalX(KeyTimes[KeyIndex + 1].Frame);
        if (EndX < 0.0f || StartX > Width)
            continue;

        if (KeyTimes[KeyIndex].Interpolation == EOdysseyPainterEditorGuideKeyInterpolation::Linear)
        {
            TArray<FVector2D> Points;
            Points.Add(FVector2D(StartX, CenterY));
            Points.Add(FVector2D(EndX, CenterY));
            FSlateDrawElement::MakeLines(OutDrawElements, InLayerId + 1, InAllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, 2.0f);
        }
        else
        {
            FLinearColor HoldColor = Color;
            HoldColor.A = 0.35f;
            FSlateDrawElement::MakeBox(OutDrawElements, InLayerId + 1,
                InAllottedGeometry.ToPaintGeometry(FVector2D(EndX - StartX, HoldBarHeight), FSlateLayoutTransform(FVector2D(StartX, CenterY - HoldBarHeight * 0.5f))),
                WhiteBrush, ESlateDrawEffect::None, HoldColor);
        }
    }

    const bool bIsSelectedGuide = mSelectedGuide.Get() == &InGuide;
    for (const FOdysseyPainterEditorGuideKeyTime& KeyTime : KeyTimes)
    {
        const float CenterX = FrameToLocalX(KeyTime.Frame);
        if (CenterX < -KeySize || CenterX > Width + KeySize)
            continue;

        const bool bIsSelected = bIsSelectedGuide && mSelectedFrame == KeyTime.Frame;
        if (bIsSelected)
            PaintKey(InAllottedGeometry, OutDrawElements, InLayerId + 2, CenterX, CenterY, KeySize + 4.0f, FLinearColor::White);
        PaintKey(InAllottedGeometry, OutDrawElements, InLayerId + 3, CenterX, CenterY, KeySize, Color);
    }
}

void SOdysseyPainterEditorGuideTimelineKeys::PaintKey(const FGeometry& InAllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 InLayerId, float InCenterX, float InCenterY, float InSize, const FLinearColor& InColor) const
{
    // A diamond is a square rotated by 45 degrees around its center.
    const FGeometry KeyGeometry = InAllottedGeometry.MakeChild(
        FVector2D(InSize, InSize),
        FSlateLayoutTransform(FVector2D(InCenterX - InSize * 0.5f, InCenterY - InSize * 0.5f)),
        FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(45.0f))),
        FVector2D(0.5f, 0.5f));
    FSlateDrawElement::MakeBox(OutDrawElements, InLayerId, KeyGeometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, InColor);
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------------------------- Mouse

FReply SOdysseyPainterEditorGuideTimelineKeys::OnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FVector2D LocalPosition = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
    UOdysseyPainterEditorGuide* Guide = FindGuideAt(LocalPosition.Y);
    if (!Guide)
        return FReply::Unhandled();

    // The context menu opens on release.
    const FKey Button = InMouseEvent.GetEffectingButton();
    if (Button == EKeys::RightMouseButton)
        return FReply::Handled();

    if (Button != EKeys::LeftMouseButton)
        return FReply::Unhandled();

    const int32 KeyFrame = FindKeyFrameAt(*Guide, LocalPosition.X);
    if (KeyFrame == INDEX_NONE)
    {
        mSelectedGuide = nullptr;
        mSelectedFrame = INDEX_NONE;
        return FReply::Unhandled();
    }

    mSelectedGuide = Guide;
    mSelectedFrame = KeyFrame;
    mIsPressingKey = true;
    mPressPosition = LocalPosition;
    return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply SOdysseyPainterEditorGuideTimelineKeys::OnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (!mIsPressingKey || !HasMouseCapture())
        return FReply::Unhandled();

    UOdysseyPainterEditorGuide* Guide = mSelectedGuide.Get();
    if (!Guide)
    {
        EndDrag();
        return FReply::Handled().ReleaseMouseCapture();
    }

    const FVector2D LocalPosition = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
    if (!mDragTransaction.IsValid())
    {
        // A locked guide's keys can still be clicked to jump to their frame, but not moved.
        if (FVector2D::Distance(LocalPosition, mPressPosition) < DragThreshold || !CanEditGuide(Guide))
            return FReply::Handled();

        mDragTransaction = MakeUnique<FScopedTransaction>(LOCTEXT("move-guide-key-transaction", "Move Guide Key"));
        Guide->Modify();
    }

    // A taken frame refuses the move: the key stays where it is until the mouse reaches a free frame.
    const int32 TargetFrame = FMath::Max(LocalXToFrame(LocalPosition.X), 0);
    if (TargetFrame != mSelectedFrame && Guide->MoveKey(mSelectedFrame, TargetFrame))
        mSelectedFrame = TargetFrame;

    return FReply::Handled();
}

FReply SOdysseyPainterEditorGuideTimelineKeys::OnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FKey Button = InMouseEvent.GetEffectingButton();
    if (Button == EKeys::RightMouseButton)
    {
        const FVector2D LocalPosition = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
        UOdysseyPainterEditorGuide* Guide = FindGuideAt(LocalPosition.Y);
        if (!Guide)
            return FReply::Unhandled();

        OpenContextMenu(InMouseEvent, Guide, FindKeyFrameAt(*Guide, LocalPosition.X), FMath::Max(LocalXToFrame(LocalPosition.X), 0));
        return FReply::Handled();
    }

    if (Button != EKeys::LeftMouseButton || !mIsPressingKey)
        return FReply::Unhandled();

    UOdysseyPainterEditorGuide* Guide = mSelectedGuide.Get();
    if (mDragTransaction.IsValid())
    {
        if (Guide)
            Guide->MarkPackageDirty();
    }
    else
    {
        // A click without drag jumps to the key's frame.
        mOnFrameRequested.ExecuteIfBound(mSelectedFrame);
    }

    EndDrag();
    return FReply::Handled().ReleaseMouseCapture();
}

FReply SOdysseyPainterEditorGuideTimelineKeys::OnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
        return FReply::Unhandled();

    const FVector2D LocalPosition = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
    UOdysseyPainterEditorGuide* Guide = FindGuideAt(LocalPosition.Y);
    if (!Guide)
        return FReply::Unhandled();

    if (CanEditGuide(Guide))
        AddKey(Guide, FMath::Max(LocalXToFrame(LocalPosition.X), 0));
    return FReply::Handled();
}

void SOdysseyPainterEditorGuideTimelineKeys::OnMouseCaptureLost(const FCaptureLostEvent& InCaptureLostEvent)
{
    EndDrag();
}

void SOdysseyPainterEditorGuideTimelineKeys::EndDrag()
{
    mIsPressingKey = false;
    mDragTransaction.Reset();
}

//--------------------------------------------------------------------------------------
//-------------------------------------------------------------------------- Hit testing

UOdysseyPainterEditorGuide* SOdysseyPainterEditorGuideTimelineKeys::FindGuideAt(float InLocalY) const
{
    const UOdysseyPainterEditorGuideTree* Tree = mGuideTree.Get();
    if (!Tree || InLocalY < 0.0f)
        return nullptr;

    TArray<FOdysseyPainterEditorGuideTreeRow> Rows;
    Tree->GetExpandedRows(Rows);
    const int32 RowIndex = FMath::FloorToInt32(InLocalY / mRowHeight);
    if (!Rows.IsValidIndex(RowIndex))
        return nullptr;

    return Rows[RowIndex].Guide;
}

int32 SOdysseyPainterEditorGuideTimelineKeys::FindKeyFrameAt(const UOdysseyPainterEditorGuide& InGuide, float InLocalX) const
{
    TArray<FOdysseyPainterEditorGuideKeyTime> KeyTimes;
    InGuide.GetKeyTimes(KeyTimes);

    int32 ClosestFrame = INDEX_NONE;
    float ClosestDistance = KeyHitRadius;
    for (const FOdysseyPainterEditorGuideKeyTime& KeyTime : KeyTimes)
    {
        const float Distance = FMath::Abs(FrameToLocalX(KeyTime.Frame) - InLocalX);
        if (Distance <= ClosestDistance)
        {
            ClosestDistance = Distance;
            ClosestFrame = KeyTime.Frame;
        }
    }
    return ClosestFrame;
}

// Same frame-to-pixel mapping as SOdysseyAnimationTimelineControl: column of frame F starts at F * FrameSize + Padding - Offset * FrameSize.

int32 SOdysseyPainterEditorGuideTimelineKeys::LocalXToFrame(float InLocalX) const
{
    const float FrameSize = mTimelinePosition->GetFrameSize();
    return FMath::FloorToInt32((InLocalX - mTimelinePosition->GetPadding()) / FrameSize + mTimelinePosition->GetOffset());
}

float SOdysseyPainterEditorGuideTimelineKeys::FrameToLocalX(int32 InFrame) const
{
    const float FrameSize = mTimelinePosition->GetFrameSize();
    return (InFrame - mTimelinePosition->GetOffset() + 0.5f) * FrameSize + mTimelinePosition->GetPadding();
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------------------- Context menu

void SOdysseyPainterEditorGuideTimelineKeys::OpenContextMenu(const FPointerEvent& InMouseEvent, UOdysseyPainterEditorGuide* InGuide, int32 InKeyFrame, int32 InLaneFrame)
{
    const TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide(InGuide);
    FMenuBuilder MenuBuilder(true, nullptr);
    // Every entry edits the guide, so a locked guide shows them all disabled.
    const FCanExecuteAction CanEdit = FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::CanEditGuide, Guide);

    if (InKeyFrame != INDEX_NONE)
    {
        MenuBuilder.BeginSection("GuideKey", FText::Format(LOCTEXT("guide-key-section", "Key at Frame {0}"), FText::AsNumber(InKeyFrame)));
        MenuBuilder.AddMenuEntry(
            LOCTEXT("guide-key-hold", "Hold"),
            LOCTEXT("guide-key-hold-tooltip", "The guide stays still until the next key."),
            FSlateIcon(),
            FUIAction(
                FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::SetKeyInterpolation, Guide, InKeyFrame, EOdysseyPainterEditorGuideKeyInterpolation::Hold),
                CanEdit,
                FIsActionChecked::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::IsKeyInterpolation, Guide, InKeyFrame, EOdysseyPainterEditorGuideKeyInterpolation::Hold)),
            NAME_None,
            EUserInterfaceActionType::RadioButton);
        MenuBuilder.AddMenuEntry(
            LOCTEXT("guide-key-linear", "Linear"),
            LOCTEXT("guide-key-linear-tooltip", "The guide moves steadily towards the next key."),
            FSlateIcon(),
            FUIAction(
                FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::SetKeyInterpolation, Guide, InKeyFrame, EOdysseyPainterEditorGuideKeyInterpolation::Linear),
                CanEdit,
                FIsActionChecked::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::IsKeyInterpolation, Guide, InKeyFrame, EOdysseyPainterEditorGuideKeyInterpolation::Linear)),
            NAME_None,
            EUserInterfaceActionType::RadioButton);
        MenuBuilder.AddMenuEntry(
            LOCTEXT("guide-key-delete", "Delete Key"),
            LOCTEXT("guide-key-delete-tooltip", "Deletes this key. A guide keeps at least one key."),
            FSlateIcon(),
            FUIAction(
                FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::RemoveKey, Guide, InKeyFrame),
                FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::CanRemoveKey, Guide)));
        MenuBuilder.EndSection();
    }
    else
    {
        MenuBuilder.AddMenuEntry(
            FText::Format(LOCTEXT("guide-key-add-here", "Add Key at Frame {0}"), FText::AsNumber(InLaneFrame)),
            FText(),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::AddKey, Guide, InLaneFrame), CanEdit));
    }

    MenuBuilder.AddMenuEntry(
        LOCTEXT("guide-key-add-current", "Add Key at Current Frame"),
        FText(),
        FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuideTimelineKeys::AddKey, Guide, static_cast<int32>(mCurrentFrame.Get())), CanEdit));

    FSlateApplication::Get().PushMenu(AsShared(), FWidgetPath(), MenuBuilder.MakeWidget(), InMouseEvent.GetScreenSpacePosition(), FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu));
}

void SOdysseyPainterEditorGuideTimelineKeys::AddKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame)
{
    UOdysseyPainterEditorGuide* Guide = InGuide.Get();
    if (!CanEditGuide(InGuide) || InFrame < 0)
        return;

    FScopedTransaction Transaction(LOCTEXT("add-guide-key-transaction", "Add Guide Key"));
    Guide->Modify();
    Guide->AddKey(InFrame);
    Guide->MarkPackageDirty();
    mSelectedGuide = InGuide;
    mSelectedFrame = InFrame;
}

void SOdysseyPainterEditorGuideTimelineKeys::RemoveKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame)
{
    UOdysseyPainterEditorGuide* Guide = InGuide.Get();
    if (!Guide || !CanRemoveKey(InGuide))
        return;

    FScopedTransaction Transaction(LOCTEXT("remove-guide-key-transaction", "Delete Guide Key"));
    Guide->Modify();
    Guide->RemoveKey(InFrame);
    Guide->MarkPackageDirty();
    if (mSelectedGuide == InGuide && mSelectedFrame == InFrame)
    {
        mSelectedGuide = nullptr;
        mSelectedFrame = INDEX_NONE;
    }
}

bool SOdysseyPainterEditorGuideTimelineKeys::CanRemoveKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide) const
{
    const UOdysseyPainterEditorGuide* Guide = InGuide.Get();
    if (!CanEditGuide(InGuide))
        return false;

    // A guide in an animation always keeps one key, so it stays visible in the dope sheet.
    TArray<FOdysseyPainterEditorGuideKeyTime> KeyTimes;
    Guide->GetKeyTimes(KeyTimes);
    return KeyTimes.Num() > 1;
}

void SOdysseyPainterEditorGuideTimelineKeys::SetKeyInterpolation(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
    UOdysseyPainterEditorGuide* Guide = InGuide.Get();
    if (!CanEditGuide(InGuide))
        return;

    FScopedTransaction Transaction(LOCTEXT("set-guide-key-interpolation-transaction", "Set Guide Key Interpolation"));
    Guide->Modify();
    Guide->SetKeyInterpolation(InFrame, InInterpolation);
    Guide->MarkPackageDirty();
}

bool SOdysseyPainterEditorGuideTimelineKeys::IsKeyInterpolation(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation) const
{
    const UOdysseyPainterEditorGuide* Guide = InGuide.Get();
    if (!Guide)
        return false;

    TArray<FOdysseyPainterEditorGuideKeyTime> KeyTimes;
    Guide->GetKeyTimes(KeyTimes);
    for (const FOdysseyPainterEditorGuideKeyTime& KeyTime : KeyTimes)
    {
        if (KeyTime.Frame == InFrame)
            return KeyTime.Interpolation == InInterpolation;
    }
    return false;
}

bool SOdysseyPainterEditorGuideTimelineKeys::CanEditGuide(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide) const
{
    const UOdysseyPainterEditorGuide* Guide = InGuide.Get();
    return Guide && !Guide->IsLockedRecursively();
}

#undef LOCTEXT_NAMESPACE
