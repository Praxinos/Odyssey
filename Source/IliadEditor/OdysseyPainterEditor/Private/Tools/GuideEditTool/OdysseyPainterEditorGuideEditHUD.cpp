// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideEditHUD.h"

#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorGuideEditTool.h"
#include "OdysseyPainterEditorGuideVisualizer.h"

FOdysseyPainterEditorGuideEditHUD::FOdysseyPainterEditorGuideEditHUD(UOdysseyPainterEditorGuideEditTool* InTool)
    : Tool(InTool)
    , Outline(MakeShared<FOdysseyHUDLineSet>())
{
    AddElement(Outline);
    for (int32 HandleIndex = 0; HandleIndex < MaxHandles; ++HandleIndex)
    {
        TSharedPtr<FOdysseyHUDHandle> Handle = MakeShared<FOdysseyHUDHandle>(FVector2D::ZeroVector);
        Handles.Add(Handle);
        AddElement(Handle);
    }
}

void FOdysseyPainterEditorGuideEditHUD::BindToolCallbacks()
{
    for (int32 HandleIndex = 0; HandleIndex < Handles.Num(); ++HandleIndex)
        BindHandleCallbacks(Handles[HandleIndex], HandleIndex);
}

void FOdysseyPainterEditorGuideEditHUD::BindHandleCallbacks(const TSharedPtr<FOdysseyHUDHandle>& Handle, int32 HandleIndex)
{
    const TWeakPtr<FOdysseyPainterEditorGuideEditHUD> WeakHUD = StaticCastSharedRef<FOdysseyPainterEditorGuideEditHUD>(AsShared());
    const TWeakPtr<FOdysseyHUDHandle> WeakHandle = Handle;

    Handle->OnDragBegin().AddLambda([WeakHUD, HandleIndex]()
    {
        TSharedPtr<FOdysseyPainterEditorGuideEditHUD> HUD = WeakHUD.Pin();
        UOdysseyPainterEditorGuideEditTool* ToolObject = HUD.IsValid() ? HUD->Tool.Get() : nullptr;
        if (ToolObject)
            ToolObject->BeginHandleDrag(HandleIndex);
    });

    Handle->OnDragged().AddLambda([WeakHUD, WeakHandle]()
    {
        TSharedPtr<FOdysseyPainterEditorGuideEditHUD> HUD = WeakHUD.Pin();
        TSharedPtr<FOdysseyHUDHandle> DraggedHandle = WeakHandle.Pin();
        UOdysseyPainterEditorGuideEditTool* ToolObject = HUD.IsValid() ? HUD->Tool.Get() : nullptr;
        if (ToolObject && DraggedHandle.IsValid())
            ToolObject->DragHandle(DraggedHandle->GetPosition());
    });

    Handle->OnDragEnd().AddLambda([WeakHUD]()
    {
        TSharedPtr<FOdysseyPainterEditorGuideEditHUD> HUD = WeakHUD.Pin();
        UOdysseyPainterEditorGuideEditTool* ToolObject = HUD.IsValid() ? HUD->Tool.Get() : nullptr;
        if (ToolObject)
            ToolObject->EndHandleDrag();
    });
}

void FOdysseyPainterEditorGuideEditHUD::DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params)
{
    UOdysseyPainterEditorGuideEditTool* ToolObject = Tool.Get();
    UOdysseyPainterEditorGuide* Guide = ToolObject ? ToolObject->GetGuide() : nullptr;
    const FOdysseyPainterEditor* Editor = ToolObject ? ToolObject->GetEditor() : nullptr;
    const bool bCanDrawHandles = Guide && Guide->IsVisibleRecursively() && Editor && Params.mCanvas && Params.mTextureWidth > 0 && Params.mTextureHeight > 0;
    const FOdysseyPainterEditorGuideVisualizer* Visualizer = bCanDrawHandles ? FOdysseyPainterEditorGuideVisualizer::Find(Guide->GetGuideType()) : nullptr;

    // Handle positions in texture pixels; only the first HandleCount handles are used by the current guide.
    TArray<FVector2D> HandlePositions;
    TArray<FVector2D> OutlinePoints;
    if (Visualizer)
    {
        const int32 Frame = Editor->GetDisplayedFrame();
        const FVector2D TextureSize(Params.mTextureWidth, Params.mTextureHeight);
        Visualizer->GetHandlePositions(*Guide, Frame, TextureSize, HandlePositions);
        Visualizer->GetEditOutline(*Guide, Frame, TextureSize, OutlinePoints);
    }
    const int32 HandleCount = FMath::Min(HandlePositions.Num(), Handles.Num());

    TArray<FOdysseyHUDLineSet::FLine> OutlineLines;
    OutlineLines.Reserve(OutlinePoints.Num());
    for (int32 PointIndex = 0; PointIndex < OutlinePoints.Num(); ++PointIndex)
        OutlineLines.Add({ OutlinePoints[PointIndex], OutlinePoints[(PointIndex + 1) % OutlinePoints.Num()] });
    Outline->SetLines(MoveTemp(OutlineLines));

    FLinearColor OutlineColor = FLinearColor::White;
    float OutlineThickness = 1.f;
    float HandleOpacity = 1.f;
    if (Guide)
        OutlineColor = Guide->Color;
    if (Guide && Visualizer && Visualizer->UsesStrokeStyle())
    {
        OutlineThickness = Guide->Thickness;
        HandleOpacity = Guide->Opacity;
    }
    Outline->SetColor(OutlineColor);
    Outline->SetThickness(OutlineThickness);
    FLinearColor HandleColor = OutlineColor;
    HandleColor.A *= HandleOpacity;

    // Handles are only used with a guide: HandleCount is zero without one.
    const bool bIsLocked = Guide && Guide->IsLockedRecursively();
    for (int32 HandleIndex = 0; HandleIndex < Handles.Num(); ++HandleIndex)
    {
        const TSharedPtr<FOdysseyHUDHandle>& Handle = Handles[HandleIndex];
        const bool bUsed = HandleIndex < HandleCount;
        Handle->SetIsVisible(TAttribute<bool>(bUsed));
        Handle->IsInteractable(bUsed && !bIsLocked);
        if (!bUsed)
            continue;

        Handle->SetColor(HandleColor);
        Handle->SetPosition(HandlePositions[HandleIndex]);
    }
}
