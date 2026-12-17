// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideEditTool.h"

#include "GeomTools.h"
#include "InputCoreTypes.h"
#include "ScopedTransaction.h"

#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorGuideEditHUD.h"
#include "OdysseyPainterEditorGuideVisualizer.h"
#include "OdysseyPainterEditorSettings.h"
#include "OdysseyPainterEditorSource.h"

#define LOCTEXT_NAMESPACE "PainterEditorGuideEditTool"

UOdysseyPainterEditorGuideEditTool::UOdysseyPainterEditorGuideEditTool()
{
    mIsTemporaryTool = true;
    TSharedRef<FOdysseyPainterEditorGuideEditHUD> GuideEditHUD = MakeShared<FOdysseyPainterEditorGuideEditHUD>(this);
    GuideEditHUD->BindToolCallbacks();
    mHUD->AddElement(GuideEditHUD);
}

void UOdysseyPainterEditorGuideEditTool::SetGuide(UOdysseyPainterEditorGuide* InGuide)
{
    Guide = InGuide;
    ActiveHandle = INDEX_NONE;
    ActiveDrag = EOdysseyPainterEditorGuideDrag::None;
}


UOdysseyPainterEditorGuide* UOdysseyPainterEditorGuideEditTool::GetGuide() const
{
    return Guide;
}

bool UOdysseyPainterEditorGuideEditTool::IsActivable() const
{
    const FOdysseyPainterEditor* Editor = GetEditor();
    return Guide && Guide->IsVisibleRecursively() && !Guide->IsLockedRecursively() && Editor && Editor->GetSource().IsValid() && Super::IsActivable();
}

void UOdysseyPainterEditorGuideEditTool::Inactivate()
{
    ActiveHandle = INDEX_NONE;
    ActiveDrag = EOdysseyPainterEditorGuideDrag::None;
    Transaction.Reset();
    Super::Inactivate();
}

FText UOdysseyPainterEditorGuideEditTool::GetTooltip() const
{
    return LOCTEXT("edit-guide-tooltip", "Edit the selected guide in the viewport");
}

void UOdysseyPainterEditorGuideEditTool::BeginHandleDrag(int32 HandleIndex)
{
    if (!Guide || !Guide->IsVisibleRecursively() || Guide->IsLockedRecursively() || HandleIndex < 0 || HandleIndex >= FOdysseyPainterEditorGuideEditHUD::MaxHandles)
        return;

    ActiveHandle = HandleIndex;
    Transaction = MakeUnique<FScopedTransaction>(LOCTEXT("move-guide-handle", "Move Guide Handle"));
    Guide->Modify();
}

void UOdysseyPainterEditorGuideEditTool::DragHandle(const FVector2D& TexturePosition)
{
    int32 Frame = INDEX_NONE;
    FVector2D TextureSize;
    const FOdysseyPainterEditorGuideVisualizer* Visualizer = nullptr;
    if (ActiveHandle == INDEX_NONE || !FindEditContext(Frame, TextureSize, Visualizer))
        return;
    Visualizer->SetHandlePosition(*Guide, Frame, ActiveHandle, TexturePosition, TextureSize);
}

void UOdysseyPainterEditorGuideEditTool::EndHandleDrag()
{
    if (ActiveHandle != INDEX_NONE && Guide)
    {
        Guide->MarkPackageDirty();
        Guide->PostEditChange();
    }
    ActiveHandle = INDEX_NONE;
    Transaction.Reset();
}

bool UOdysseyPainterEditorGuideEditTool::OnMouseDown(const FOdysseyPoint& InPointInTexture, const FKey& InKey)
{
    Super::OnMouseDown(InPointInTexture, InKey);
    if (InKey != EKeys::LeftMouseButton || !Guide || !Guide->IsVisibleRecursively() || Guide->IsLockedRecursively())
        return false;

    const FVector2D Position(InPointInTexture.x, InPointInTexture.y);
    ActiveDrag = FindDragAt(Position);
    if (ActiveDrag == EOdysseyPainterEditorGuideDrag::None)
        return false;

    LastDragPosition = Position;
    Transaction = MakeUnique<FScopedTransaction>(ActiveDrag == EOdysseyPainterEditorGuideDrag::Move ? LOCTEXT("move-guide", "Move Guide") : LOCTEXT("rotate-guide", "Rotate Guide"));
    Guide->Modify();
    return true;
}

void UOdysseyPainterEditorGuideEditTool::OnMouseHover(const FOdysseyPoint& InPointInTexture)
{
    Super::OnMouseHover(InPointInTexture);
    switch (FindDragAt(FVector2D(InPointInTexture.x, InPointInTexture.y)))
    {
    case EOdysseyPainterEditorGuideDrag::Move:
        mMouseCursor = EMouseCursor::GrabHand;
        break;
    case EOdysseyPainterEditorGuideDrag::Rotate:
        mMouseCursor = EMouseCursorCustom::CircleClockwise;
        break;
    default:
        mMouseCursor = GetDefault<UOdysseyPainterEditorSettings>()->GetToolMouseCursor();
        break;
    }
}

void UOdysseyPainterEditorGuideEditTool::OnMouseDrag(const FOdysseyPoint& InPointInTexture)
{
    Super::OnMouseDrag(InPointInTexture);
    int32 Frame = INDEX_NONE;
    FVector2D TextureSize;
    const FOdysseyPainterEditorGuideVisualizer* Visualizer = nullptr;
    if (ActiveDrag == EOdysseyPainterEditorGuideDrag::None || !FindEditContext(Frame, TextureSize, Visualizer))
        return;

    const FVector2D Position(InPointInTexture.x, InPointInTexture.y);
    if (ActiveDrag == EOdysseyPainterEditorGuideDrag::Move)
        Visualizer->Translate(*Guide, Frame, Position - LastDragPosition, TextureSize);
    else
        Visualizer->Rotate(*Guide, Frame, LastDragPosition, Position, TextureSize);
    LastDragPosition = Position;
}

bool UOdysseyPainterEditorGuideEditTool::OnMouseUp(const FOdysseyPoint& InPointInTexture, const FKey& InKey)
{
    Super::OnMouseUp(InPointInTexture, InKey);
    if (ActiveDrag == EOdysseyPainterEditorGuideDrag::None)
        return false;

    if (Guide)
    {
        Guide->MarkPackageDirty();
        Guide->PostEditChange();
    }
    ActiveDrag = EOdysseyPainterEditorGuideDrag::None;
    Transaction.Reset();
    return true;
}

bool UOdysseyPainterEditorGuideEditTool::FindEditContext(int32& OutFrame, FVector2D& OutTextureSize, const FOdysseyPainterEditorGuideVisualizer*& OutVisualizer) const
{
    const FOdysseyPainterEditor* Editor = GetEditor();
    if (!Guide || !Editor)
        return false;
    const TSharedPtr<FOdysseyPainterEditorSource> Source = Editor->GetSource();
    if (!Source.IsValid())
        return false;
    const int SourceWidth = Source->Width();
    const int SourceHeight = Source->Height();
    if (SourceWidth <= 0 || SourceHeight <= 0)
        return false;
    // Key the frame the user sees, which differs from the current frame while paused after playback.
    OutFrame = Editor->GetDisplayedFrame();
    // No frame means no animation player to key against: leave the guide untouched.
    if (OutFrame == INDEX_NONE)
        return false;
    OutVisualizer = FOdysseyPainterEditorGuideVisualizer::Find(Guide->GetGuideType());
    if (!OutVisualizer)
        return false;
    OutTextureSize = FVector2D(SourceWidth, SourceHeight);
    return true;
}

EOdysseyPainterEditorGuideDrag UOdysseyPainterEditorGuideEditTool::FindDragAt(const FVector2D& InTexturePosition) const
{
    int32 Frame = INDEX_NONE;
    FVector2D TextureSize;
    const FOdysseyPainterEditorGuideVisualizer* Visualizer = nullptr;
    if (!FindEditContext(Frame, TextureSize, Visualizer))
        return EOdysseyPainterEditorGuideDrag::None;

    TArray<FVector2D> Outline;
    Visualizer->GetEditOutline(*Guide, Frame, TextureSize, Outline);
    if (Outline.IsEmpty())
        return EOdysseyPainterEditorGuideDrag::None;
    if (FGeomTools2D::IsPointInPolygon(InTexturePosition, Outline))
        return EOdysseyPainterEditorGuideDrag::Move;
    return EOdysseyPainterEditorGuideDrag::Rotate;
}

bool UOdysseyPainterEditorGuideEditTool::OnKeyDown(const FKey& Key)
{
    if (Key == EKeys::Enter || Key == EKeys::Escape)
    {
        if (FOdysseyPainterEditor* Editor = GetEditor())
            Editor->InactivateTemporaryTool();
        return true;
    }
    return false;
}

#undef LOCTEXT_NAMESPACE
