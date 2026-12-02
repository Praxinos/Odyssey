// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Tools/OdysseyPainterEditorTool.h"
#include "IDetailCustomization.h"
#include "Widgets/SWidget.h"
#include "OdysseyPainterEditorAnimationOutOfPegsTool.generated.h"

class FOdysseyPaintEngine;
class UOdysseyAnimationLayer;
class FOdysseyHUDPolygon;
class FOdysseyHUDHandle;
class FOdysseyHUDLine;
class UOdysseyAnimationCell;

UCLASS()
class ODYSSEYPAINTEREDITOR_API UOdysseyPainterEditorAnimationOutOfPegsTool :
    public UOdysseyPainterEditorTool
{
    GENERATED_BODY()

public:
    // Destructor
    virtual ~UOdysseyPainterEditorAnimationOutOfPegsTool();

    //Constructor
    UOdysseyPainterEditorAnimationOutOfPegsTool();

public:
    virtual void Load();

    //OdysseyPainterEditorTool overrides
    virtual bool OnMouseDown(const FOdysseyPoint& iPointInTexture, const FKey& iKey) override;
    virtual bool OnMouseUp(const FOdysseyPoint& iPointInTexture, const FKey& iKey) override;
    virtual void OnMouseHover(const FOdysseyPoint& iPointInTexture) override;
    virtual void OnMouseDrag(const FOdysseyPoint& iPointInTexture) override;

public:
    virtual void PostEditChangeProperty( FPropertyChangedEvent& iEvent) override;

public:
    UOdysseyAnimationCell* GetCell() const;
    void SetCell(UOdysseyAnimationCell* iCell);

private:
    void OnCellOutOfPegsChanged(bool iIsInteractive);
    void OnLighttableChanged();
    void RebuildHUD();
    void RefreshHUD();
    FVector2D GetCenter() const;

    void OnTopLeftHandleDragBegin();
    void OnTopHandleDragBegin();
    void OnTopRightHandleDragBegin();
    void OnRightHandleDragBegin();
    void OnBottomRightHandleDragBegin();
    void OnBottomHandleDragBegin();
    void OnBottomLeftHandleDragBegin();
    void OnLeftHandleDragBegin();
    void OnRotationHandleDragBegin();

    void OnTopLeftHandleDragged();
    void OnTopHandleDragged();
    void OnTopRightHandleDragged();
    void OnRightHandleDragged();
    void OnBottomRightHandleDragged();
    void OnBottomHandleDragged();
    void OnBottomLeftHandleDragged();
    void OnLeftHandleDragged();
    void OnRotationHandleDragged();

    void OnTopLeftHandleDragEnd();
    void OnTopHandleDragEnd();
    void OnTopRightHandleDragEnd();
    void OnRightHandleDragEnd();
    void OnBottomRightHandleDragEnd();
    void OnBottomHandleDragEnd();
    void OnBottomLeftHandleDragEnd();
    void OnLeftHandleDragEnd();
    void OnRotationHandleDragEnd();

public:
    /** Reset the parameters of the Out-of-pegs on the current Cell. */
    UFUNCTION(BlueprintCallable, Category="Actions", CallInEditor)
    void Reset();

    /** Cancel the Out-of-pegs on all the Cells of the current Layer. */
    UFUNCTION(BlueprintCallable, Category="Actions", CallInEditor)
    void ResetAll();

public:
    /** Translation in pixels */
    UPROPERTY(EditAnywhere, Category="Out Of Pegs", meta=(LinearDeltaSensitivity="5", Delta="1"))
    FVector2D Pan = FVector2D(0, 0);

    /** Rotation in degrees */
    UPROPERTY(EditAnywhere, Category="Out Of Pegs", meta=(LinearDeltaSensitivity="15", Delta = "1", Units = "Degrees"))
    float Rotation = 0.f;

    /** Scale in percent */
    UPROPERTY(EditAnywhere, Category="Out Of Pegs", meta=(ClampMin = "0.1", UIMin = "0.1", LinearDeltaSensitivity = "15", Delta = "1", Units="Percent"))
    FVector2D Scale = FVector2D( 100.f, 100.f );

private:
    UOdysseyAnimationLayer* mLayer;
    UOdysseyAnimationCell* mCell;
    TSharedPtr<FOdysseyHUDPolygon> mTransformHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformTopLeftHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformTopHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformTopRightHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformRightHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformBottomRightHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformBottomHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformBottomLeftHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformLeftHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDHandle> mTransformRotationHandleHUD = nullptr;
    TSharedPtr<FOdysseyHUDLine> mTransformRotationLineHUD = nullptr;

    FVector2D mRotationCenter;

    bool mIsPanning = false;
    FVector2D mPanPointReference;
    FVector2D mPanReference;

    /* class FOdysseyHUDPolygon* mLeftPegHUD = nullptr;
    class FOdysseyHUDPolygon* mRightPegHUD = nullptr;
    class FOdysseyHUDCircle* mCenterPegHUD = nullptr; */

    FVector2D mScaleCenter;
    float mScaleDistanceReference;
    FVector2D mScaleReference;
};

class FOdysseyPainterEditorAnimationOutOfPegsToolDetails : public IDetailCustomization
{
public:
    /** Makes a new instance of this detail layout class for a specific detail view requesting it */
    static TSharedRef<IDetailCustomization> MakeInstance();

    // IDetailCustomization interface
    virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override;
    // End of IDetailCustomization interface
};
