// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyPainterEditorRasterDrawingTool.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "OdysseyBrushAssetBase.h"
#include "OdysseyMediaRaster.h"
#include "Editing/OdysseyRasterBlockEdit.h"
#include "OdysseyRasterContent.h"
#include "OdysseyBlendParametersOverrides.h"
#include "OdysseyBrushOptionsOverrides.h"

#include "PropertyHandle.h"
#include "Toolkits/BaseToolkit.h"
#include "ToolMenu.h"
#include "UObject/Package.h"

#include "OdysseyFreehandShape.h"
#include "OdysseyLineShape.h"
#include "OdysseyRectangleShape.h"
#include "OdysseyPolygonShape.h"
#include "OdysseyEllipseShape.h"
#include "OdysseyBezierShape.h"

#include "ISinglePropertyView.h"
#include "UObject/OdysseyObjectEditorUtils.h"
#include "Widgets/Layout/SWrapBox.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorSettings.h"
#include "OdysseyPainterEditorSource.h"
#include "OdysseyMediaProvider.h"
#include "OdysseyPainterEditorCommands.h"
#include "Interpolation/OdysseyInterpolationBezier.h"
#include "Interpolation/OdysseyInterpolationCatmullRom.h"
#include "Interpolation/OdysseyInterpolationLine.h"
#include "OdysseyFreehandShapeOverrides.h"
#include "OdysseyPainterEditorRasterSelection.h"
#include "ScopedTransaction.h"
#include "OdysseyPainterEditorRasterDrawingToolOverrides.h"
#include "OdysseyPainterEditorRasterDrawingToolCustomization.h"

#include "OdysseyHUDElement.h"
#include "OdysseyRasterContentBlocks.h"
#include "SOdysseySinglePropertyView.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

//--------------------------------------------------------------------------------------
//----------------------------------------------------------- Construction / Destruction
UOdysseyPainterEditorRasterDrawingTool::~UOdysseyPainterEditorRasterDrawingTool()
{
}

UOdysseyPainterEditorRasterDrawingTool::UOdysseyPainterEditorRasterDrawingTool()
    : Super()
    //Properties
    , Brush(nullptr)
    , BrushInstance(nullptr)
    , BrushOptions(CreateDefaultSubobject<UOdysseyBrushOptions>("UOdysseyPainterEditorRasterDrawingTool::BrushOptions", true))
    //Internal
    , mPaintEngine()
    , mBrushContexts(nullptr)
    , mBaseSize(0)
    , mShapeHUD(MakeShared<FOdysseyHUDElement>())
{
    FCoreUObjectDelegates::OnObjectsReinstanced.AddUObject(this, &UOdysseyPainterEditorRasterDrawingTool::OnBlueprintReinstanced);

    mIconStyleSet = FName(TEXT("PainterEditor.ToolsTab.DrawingTool64"));

    mHUD->AddElement(mShapeHUD);

    Shapes.AddShapeType(EOdysseyShapeType::kFreehand, CreateShape<UOdysseyFreehandShape>("UOdysseyPainterEditorRasterDrawingTool::FreehandShape"));
    Shapes.AddShapeType(EOdysseyShapeType::kLine, CreateShape<UOdysseyLineShape>("UOdysseyPainterEditorRasterDrawingTool::LineShape"));
    Shapes.AddShapeType(EOdysseyShapeType::kRectangle, CreateShape<UOdysseyRectangleShape>("UOdysseyPainterEditorRasterDrawingTool::RectangleShape"));
    Shapes.AddShapeType(EOdysseyShapeType::kPolygon, CreateShape<UOdysseyPolygonShape>("UOdysseyPainterEditorRasterDrawingTool::PolygonShape"));
    Shapes.AddShapeType(EOdysseyShapeType::kEllipse, CreateShape<UOdysseyEllipseShape>("UOdysseyPainterEditorRasterDrawingTool::EllipseShape"));
    Shapes.AddShapeType(EOdysseyShapeType::kBezier, CreateShape<UOdysseyBezierShape>("UOdysseyPainterEditorRasterDrawingTool::BezierShape"));

    Shapes.SetActiveShapeType(EOdysseyShapeType::kFreehand);
}

template<class T>
T*
UOdysseyPainterEditorRasterDrawingTool::CreateShape(FName iName)
{
    T* shape = CreateDefaultSubobject<T>(iName, true);

    shape->OnBegin().AddUObject(this, &UOdysseyPainterEditorRasterDrawingTool::OnShapeBegin);
    shape->OnInteractive().AddUObject(this, &UOdysseyPainterEditorRasterDrawingTool::OnShapeInteractive);
    shape->OnContourCommit().AddUObject(this, &UOdysseyPainterEditorRasterDrawingTool::OnShapeCommit);
    shape->OnAbort().AddUObject(this, &UOdysseyPainterEditorRasterDrawingTool::OnShapeAbort);

    shape->SetHUD( mShapeHUD );

    return shape;
}

//--------------------------------------------------------------------------------------
//---------------------------------------------------------------- OdysseyPainterEditorTool overrides

void
UOdysseyPainterEditorRasterDrawingTool::Activate()
{
    if( !Brush )
    {
        //Set Default Brush
        UOdysseyPainterEditorSettings* settings = UOdysseyPainterEditorSettings::Get();
        if (settings)
            Brush = settings->BrushDefaults.DefaultBrush.LoadSynchronous();
    }

    BrushOptions->SetColor(FOdysseyBrushColor(GetEditor()->PaintColor()));

    //Create the BrushInstance to use for drawing
    if (!BrushInstance)
    {
        CreateBrushInstance(true);
    }
    else
    {
        ConfigureBrushInstance(BrushInstance);
        BrushInstance->ExecuteStateChanged();
    }

    TObjectPtr<UOdysseyPainterEditorRasterSelection> rasterSelection = GetEditor()->RasterSelection();
    rasterSelection->OnChanged().AddUObject(this, &UOdysseyPainterEditorRasterDrawingTool::OnRasterSelectionChanged);
    if (!rasterSelection->IsEmpty())
        mPaintEngine.SetMaskBlock(rasterSelection->GetBlock());

    Super::Activate();
}

void
UOdysseyPainterEditorRasterDrawingTool::Inactivate()
{
    mPaintEngine.SetMaskBlock(nullptr);

    TObjectPtr<UOdysseyPainterEditorRasterSelection> rasterSelection = GetEditor()->RasterSelection();
    rasterSelection->OnChanged().RemoveAll(this);

    //Unload() ends the shape and the edit
    Super::Inactivate();
}

void
UOdysseyPainterEditorRasterDrawingTool::Unload()
{
    //The edited layer or frame changes: the shape and its edit belong to the previous one
    Shapes.GetActiveShape()->Abort();
    mPaintEngine.EndEdit();
    //The brush must not keep the freed paint block alive
    if ( BrushInstance )
        BrushInstance->SetBlock(nullptr);

    Super::Unload();
}

void
UOdysseyPainterEditorRasterDrawingTool::Reset()
{
    Super::Reset();
    RecreateBrushInstance(true);
}

void
UOdysseyPainterEditorRasterDrawingTool::BeginInteractiveMode()
{
    BrushOptions->BeginInteractiveMode();
}

void
UOdysseyPainterEditorRasterDrawingTool::EndInteractiveMode()
{
    BrushOptions->EndInteractiveMode();
}

bool
UOdysseyPainterEditorRasterDrawingTool::HasRadius() const
{
    return true;
}

void
UOdysseyPainterEditorRasterDrawingTool::SetRadius(float Radius)
{
    BrushOptions->SetSize(Radius * 2.f);
}

float
UOdysseyPainterEditorRasterDrawingTool::GetRadius() const
{
    return BrushOptions->GetSize() / 2.f;
}

bool
UOdysseyPainterEditorRasterDrawingTool::IsActivable() const
{
    return GetEditor()->GetCurrentMediaProvider().HasMedia<FOdysseyMediaRaster>();
}

bool
UOdysseyPainterEditorRasterDrawingTool::OnMouseDown(const FOdysseyPoint& iPointInTexture, const FKey& iKey)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::OnMouseDown);
    UOdysseyPainterEditorTool::OnMouseDown(iPointInTexture, iKey);

    if (iKey != EKeys::LeftMouseButton)
        return false;

    TSharedPtr<FOdysseyMediaRaster> mediaRaster = GetMediaRasterFromEditor(true);
    if (!mediaRaster)
        return false;

    //Keep the edit of a shape drawn with several clicks, begin an edit otherwise
    if (!BeginOrKeepEdit(mPaintEngine, mediaRaster))
        return false;
    if ( BrushInstance )
        BrushInstance->SetBlock(mPaintEngine.GetPaintBlock());

    mSubPixelPoint = iPointInTexture;
    if (!SubPixel)
    {
        mSubPixelPoint.x = FMath::Floor(mSubPixelPoint.x) + 0.5f;
        mSubPixelPoint.y = FMath::Floor(mSubPixelPoint.y) + 0.5f;
    }

    return Shapes.GetActiveShape()->OnMouseDown(mSubPixelPoint, iKey);
}

bool
UOdysseyPainterEditorRasterDrawingTool::OnMouseUp(const FOdysseyPoint& iPointInTexture, const FKey& iKey)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::OnMouseUp);
    if (iKey != EKeys::LeftMouseButton)
        return false;

    const TSharedPtr<FOdysseyMediaRaster> EditedMediaRaster = GetMediaRasterFromEditor(false);
    if (!IsEditing(mPaintEngine, EditedMediaRaster))
    {
        Shapes.GetActiveShape()->Abort();
        return false;
    }

    mSubPixelPoint = iPointInTexture;
    if (!SubPixel)
    {
        mSubPixelPoint.x = FMath::Floor(mSubPixelPoint.x) + 0.5f;
        mSubPixelPoint.y = FMath::Floor(mSubPixelPoint.y) + 0.5f;
    }

    return Shapes.GetActiveShape()->OnMouseUp(mSubPixelPoint, iKey);
}

void
UOdysseyPainterEditorRasterDrawingTool::OnMouseHover(const FOdysseyPoint& iPointInTexture)
{
    if (!GetMediaRasterFromEditor(false))
        return;

    if (BrushInstance)
        BrushInstance->StrokeMoveTo(iPointInTexture);

    mSubPixelPoint = iPointInTexture;
    if (!SubPixel)
    {
        mSubPixelPoint.x = FMath::Floor(mSubPixelPoint.x) + 0.5f;
        mSubPixelPoint.y = FMath::Floor(mSubPixelPoint.y) + 0.5f;
    }

    Shapes.GetActiveShape()->OnMouseHover(mSubPixelPoint);
}

void
UOdysseyPainterEditorRasterDrawingTool::OnMouseDrag(const FOdysseyPoint& iPointInTexture)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::OnMouseDrag);
    const TSharedPtr<FOdysseyMediaRaster> EditedMediaRaster = GetMediaRasterFromEditor(false);
    if (!IsEditing(mPaintEngine, EditedMediaRaster))
    {
        Shapes.GetActiveShape()->Abort();
        return;
    }

    FOdysseyPoint point = iPointInTexture;
    if (!SubPixel)
    {
        point.x = FMath::Floor(point.x) + 0.5f;
        point.y = FMath::Floor(point.y) + 0.5f;

        if (mSubPixelPoint == point)
            return;
    }

    mSubPixelPoint = point;

    Shapes.GetActiveShape()->OnMouseDrag(point);
}

bool
UOdysseyPainterEditorRasterDrawingTool::OnKeyDown(const FKey& iKey)
{
    if (!GetMediaRasterFromEditor(false))
        return false;

    return Shapes.GetActiveShape()->OnKeyDown(iKey);
}

bool
UOdysseyPainterEditorRasterDrawingTool::OnKeyUp(const FKey& iKey)
{
    if (!GetMediaRasterFromEditor(false))
        return false;

    return Shapes.GetActiveShape()->OnKeyUp(iKey);
}

void
UOdysseyPainterEditorRasterDrawingTool::Tick(float iDeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::Tick);
    if (!GetMediaRasterFromEditor(false))
        return;

    if( !BrushInstance )
        return;

    mWorker.Push([this, iDeltaTime]()
    {
        //Execute a the brush tick node before executing anything else
        BrushInstance->Tick(iDeltaTime, false);
    });

    //Ticke the shape
    Shapes.GetActiveShape()->Tick(iDeltaTime);

    mWorker.ExecuteFor(1000/60); //60fps

    BrushInstance->StrokeFlush();

    //Update the paintEngine
    mPaintEngine.Update(BlendParameters);
}

void
UOdysseyPainterEditorRasterDrawingTool::Flush()
{
    mWorker.Finish();

    if( BrushInstance )
        BrushInstance->StrokeFlush();
}

void
UOdysseyPainterEditorRasterDrawingTool::Commit()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::Commit);
    FScopedTransaction transaction(LOCTEXT("raster-drawing-tool.transaction.paint-stroke", "Paint Stroke"));
    mPaintEngine.Commit(BlendParameters);

    FOdysseyPainterEditor* editor = GetEditor();
    TSharedPtr<FOdysseyPainterEditorSource> source = editor->GetSource();
    if (source)
        source->RecordCurrentFrameUndo();
}

void UOdysseyPainterEditorRasterDrawingTool::BindShortcuts(TSharedPtr<FUICommandList> iCommandList)
{
    Super::BindShortcuts(iCommandList);

    const FOdysseyPainterEditorCommands& painterEditorToolCommands = FOdysseyPainterEditorCommands::Get();

    #define MAP_ACTION(action, ...) iCommandList->MapAction( action, FExecuteAction::CreateUObject( this, &UOdysseyPainterEditorRasterDrawingTool::__VA_ARGS__ ) );
    #define MAP_ACTION_REPEAT(action, ...) iCommandList->MapAction( action, FExecuteAction::CreateUObject( this, &UOdysseyPainterEditorRasterDrawingTool::__VA_ARGS__ ), EUIActionRepeatMode::RepeatEnabled );

    MAP_ACTION(painterEditorToolCommands.RecreateBrush, RecreateBrushInstance, true)
    MAP_ACTION_REPEAT(painterEditorToolCommands.IncreaseBrushSize, AddSize, 1)
    MAP_ACTION_REPEAT(painterEditorToolCommands.DecreaseBrushSize, AddSize, -1)

    for(TPair<TSharedPtr<FUICommandInfo>, EOdysseyBlendMode> Pair : painterEditorToolCommands.SetToolBlendMode)
    {
        MAP_ACTION(Pair.Key, SetBlendMode, Pair.Value )
    }

    for(TPair<TSharedPtr<FUICommandInfo>, EOdysseyColorBlendMode> Pair : painterEditorToolCommands.SetToolColorBlendMode)
    {
        MAP_ACTION(Pair.Key, SetColorBlendMode, Pair.Value )
    }

    for(TPair<TSharedPtr<FUICommandInfo>, EOdysseyAlphaBlendMode> Pair : painterEditorToolCommands.SetToolAlphaBlendMode)
    {
        MAP_ACTION(Pair.Key, SetAlphaBlendMode, Pair.Value )
    }

    #undef MAP_ACTION
}

void
UOdysseyPainterEditorRasterDrawingTool::ExtendMenu( TSharedRef<FExtender> iExtender )
{
    Super::ExtendMenu(iExtender);
}

void
UOdysseyPainterEditorRasterDrawingTool::ExtendToolbar( UToolMenu* iToolMenu )
{
    Super::ExtendToolbar(iToolMenu);

    FToolMenuSection& section = iToolMenu->AddSection(NAME_None);
    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, BrushOptions, UOdysseyBrushOptions::GetSizePropertyName(), FSinglePropertyParams())
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
            ],
            FText()
        )
    );

    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), FSinglePropertyParams())
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
                .OnOverridePropertyHandle_Lambda(
                    [](TSharedPtr<IPropertyHandle> iHandle)
                    {
                        return iHandle->GetChildHandle("Opacity");
                    }
                )
            ],
            FText()
        )
    );

    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, BrushOptions, UOdysseyBrushOptions::GetFlowPropertyName(), FSinglePropertyParams())
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
            ],
            FText()
        )
    );

    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), FSinglePropertyParams())
                .Visibility_Lambda([this](){ return BlendParameters.GetIsComposite() ? EVisibility::Collapsed : EVisibility::Visible; })
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
                .OnOverridePropertyHandle_Lambda(
                    [](TSharedPtr<IPropertyHandle> iHandle)
                    {
                        return iHandle->GetChildHandle("BlendMode");
                    }
                )
            ],
            FText()
        )
    );

    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), FSinglePropertyParams())
                .Visibility_Lambda([this](){ return BlendParameters.GetIsComposite() ? EVisibility::Visible : EVisibility::Collapsed; })
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
                .OnOverridePropertyHandle_Lambda(
                    [](TSharedPtr<IPropertyHandle> iHandle)
                    {
                        return iHandle->GetChildHandle("CompositeColorBlendMode");
                    }
                )
            ],
            FText()
        )
    );

    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), FSinglePropertyParams())
                .Visibility_Lambda([this](){ return BlendParameters.GetIsComposite() ? EVisibility::Visible : EVisibility::Collapsed; })
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
                .OnOverridePropertyHandle_Lambda(
                    [](TSharedPtr<IPropertyHandle> iHandle)
                    {
                        return iHandle->GetChildHandle("CompositeAlphaBlendMode");
                    }
                )
            ],
            FText()
        )
    );

    section.AddEntry(
        FToolMenuEntry::InitToolBarButton(
            NAME_None,
            FUIAction(
                FExecuteAction::CreateLambda(
                    [this]()
                    {
                        FOdysseyBlendParameters value = BlendParameters;
                        value.SetEraserMode(!value.GetEraserMode());
                        FOdysseyObjectEditorUtils::SetPropertyValue(this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), value);
                    }
                ),
                FCanExecuteAction::CreateLambda([](){ return true;}),
                FIsActionChecked::CreateLambda([this](){ return BlendParameters.GetEraserMode();})
            ),
            FText(),
            LOCTEXT("raster-drawing-tool.toolbar.eraser-mode.tooltip", "Toggles the tool Eraser Mode"),
            FSlateIcon("OdysseyStyle", "PainterEditor.TopBar.Eraser32"),
            EUserInterfaceActionType::ToggleButton
        )
    );
}

//--------------------------------------------------------------------------------------
//---------------------------------------------------------------------- Shape Callbacks

void
UOdysseyPainterEditorRasterDrawingTool::BeginStroke()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::BeginStroke);
    if (!BrushInstance)
    {
        UE_LOG(LogTemp, Warning, TEXT("Cannot draw whithout a brush instance") );
        return;
    }

    //StrokeBegin does not draw anything
    if (!BrushInstance->StrokeBegin())
    {
        UE_LOG(LogTemp, Warning, TEXT("Failed to call UOdysseyBrushAssetBase::StrokeBegin() from StrokeEngine"));
        return;
    }
}

void
UOdysseyPainterEditorRasterDrawingTool::StrokeTo( const TArray<FOdysseyPoint>& iPoints )
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::StrokeTo);
    if (!BrushInstance)
    {
        UE_LOG(LogTemp, Warning, TEXT("Cannot draw whithout a brush instance") );
        return;
    }

    TArray<FOdysseyPoint> points = mAdaptShapePointsDelegate.IsBound() ? mAdaptShapePointsDelegate.Execute(iPoints) : iPoints;

    TArray<UOdysseyBrushAssetBase::FStep> steps = BrushInstance->StepsTo(points);
    for (int j = 0; j < steps.Num(); j++)
    {
        mWorker.Push([this, step = steps[j]]()
        {
            if (!BrushInstance->StrokeStep(step))
                UE_LOG(LogTemp, Warning, TEXT("Failed to call UOdysseyBrushAssetBase::StrokeStep() from StrokeEngine"));
        });
    }
}

void
UOdysseyPainterEditorRasterDrawingTool::StrokeEnd()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::StrokeEnd);
    if (!BrushInstance)
    {
        UE_LOG(LogTemp, Warning, TEXT("Cannot draw whithout a brush instance") );
        return;
    }

    mWorker.Push([this]()
    {
        if (!BrushInstance->StrokeEnd())
            UE_LOG(LogTemp, Warning, TEXT("Failed to call UOdysseyBrushAssetBase::StrokeTo() from StrokeEngine") );
    });
}

float
UOdysseyPainterEditorRasterDrawingTool::AdaptShapeStep(float iStep)
{
    return (iStep / 100.f) * BrushOptions->GetSize();
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------------------------ Setters

void
UOdysseyPainterEditorRasterDrawingTool::SetBrushContexts(TArray<FOdysseyBrushContext*>* iContexts)
{
    mBrushContexts = iContexts;
}

void
UOdysseyPainterEditorRasterDrawingTool::RecreateBrushInstance(bool iApplyOverrides)
{
    DestroyBrushInstance();
    CreateBrushInstance(iApplyOverrides);
}

void
UOdysseyPainterEditorRasterDrawingTool::RefreshBrushInstance(bool iApplyOverrides)
{
    if (!BrushInstance)
        return;

    if (iApplyOverrides)
        ApplyOverrides(BrushInstance);

    ConfigureBrushInstance(BrushInstance);
    BrushInstance->ExecuteSelected();
    BrushInstance->ExecuteStateChanged();
}

void
UOdysseyPainterEditorRasterDrawingTool::AddSize(int iAmount)
{
    float value = FMath::Max(BrushOptions->GetSize() + iAmount, 0.f);
    BrushOptions->SetSize(value);
}

void
UOdysseyPainterEditorRasterDrawingTool::SetAlphaBlendMode(EOdysseyAlphaBlendMode InAlphaBlendMode)
{
    FOdysseyBlendParameters Value = BlendParameters;
    Value.SetCompositeColorBlendMode(BlendParameters.GetColorBlendMode());
    Value.SetCompositeAlphaBlendMode(InAlphaBlendMode);
    Value.SetIsComposite(true);
    FOdysseyObjectEditorUtils::SetPropertyValue(this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), Value);

}

void
UOdysseyPainterEditorRasterDrawingTool::SetColorBlendMode(EOdysseyColorBlendMode InColorBlendMode)
{
    FOdysseyBlendParameters Value = BlendParameters;
    Value.SetCompositeColorBlendMode(InColorBlendMode);
    Value.SetCompositeAlphaBlendMode(BlendParameters.GetAlphaBlendMode());
    Value.SetIsComposite(true);
    FOdysseyObjectEditorUtils::SetPropertyValue(this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), Value);
}

void
UOdysseyPainterEditorRasterDrawingTool::SetBlendMode(EOdysseyBlendMode InBlendMode)
{
    FOdysseyBlendParameters Value = BlendParameters;
    Value.SetBlendMode(InBlendMode);
    Value.SetIsComposite(false);
    FOdysseyObjectEditorUtils::SetPropertyValue(this, GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BlendParameters), Value);
}

void
UOdysseyPainterEditorRasterDrawingTool::SetBaseSize(float iValue)
{
    mBaseSize = iValue;
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------------------------ Getters

void
UOdysseyPainterEditorRasterDrawingTool::SetBrush(UOdysseyBrush* iBrush)
{
    Brush = iBrush;
    BrushChanged();
}

UOdysseyBrush*
UOdysseyPainterEditorRasterDrawingTool::GetBrush() const
{
    return Brush;
}

UOdysseyBrushAssetBase*
UOdysseyPainterEditorRasterDrawingTool::GetBrushInstance() const
{
    return BrushInstance;
}

// Returns the BlendParameters
FOdysseyBlendParameters
UOdysseyPainterEditorRasterDrawingTool::GetBlendParameters() const
{
    return BlendParameters;
}

// Returns the BrushOptions
UOdysseyBrushOptions*
UOdysseyPainterEditorRasterDrawingTool::GetBrushOptions() const
{
    return BrushOptions;
}

UOdysseyPainterEditorRasterDrawingTool::FAdaptShapePoints&
UOdysseyPainterEditorRasterDrawingTool::AdaptShapePointsDelegate()
{
    return mAdaptShapePointsDelegate;
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------- Internal - BrushInstance

void
UOdysseyPainterEditorRasterDrawingTool::DestroyBrushInstance()
{
    BrushInstance = nullptr;
}

void
UOdysseyPainterEditorRasterDrawingTool::CreateBrushInstance(bool iApplyOverrides)
{
    if (!Brush)
        return;

    BrushInstance = NewObject< UOdysseyBrushAssetBase >(this, Brush->GeneratedClass);
    //Apply Overrides before setting the brushInstance in the strokeEngine properties
    //To avoid BrushInstance->StateChanged() being called each time a value changes due to overrides
    if (iApplyOverrides)
        ApplyOverrides(BrushInstance);

    ConfigureBrushInstance(BrushInstance);
    BrushInstance->ExecuteSelected();
    BrushInstance->ExecuteStateChanged();
}

void
UOdysseyPainterEditorRasterDrawingTool::ApplyOverrides(UOdysseyBrushAssetBase* iBrushInstance)
{
    UOdysseyBlendParametersOverrides* blendParametersOverrides = Cast<UOdysseyBlendParametersOverrides>(iBrushInstance->EditorOverrides[UOdysseyBlendParametersOverrides::StaticClass()]);
    if (blendParametersOverrides)
    {
        if (blendParametersOverrides->bOverride_Opacity)
            BlendParameters.SetOpacity(blendParametersOverrides->Opacity);

        if (blendParametersOverrides->bOverride_IsComposite)
            BlendParameters.SetIsComposite(blendParametersOverrides->bIsComposite);

        if (blendParametersOverrides->bOverride_EraserMode)
            BlendParameters.SetEraserMode(blendParametersOverrides->bEraserMode);

        if (blendParametersOverrides->bOverride_BlendMode)
            BlendParameters.SetBlendMode(blendParametersOverrides->BlendMode);

        if (blendParametersOverrides->bOverride_CompositeColorBlendMode)
            BlendParameters.SetCompositeColorBlendMode(blendParametersOverrides->CompositeColorBlendMode);

        if (blendParametersOverrides->bOverride_CompositeAlphaBlendMode)
            BlendParameters.SetCompositeAlphaBlendMode(blendParametersOverrides->CompositeAlphaBlendMode);
    }

    UOdysseyBrushOptionsOverrides* brushOptionsOverrides = Cast<UOdysseyBrushOptionsOverrides>(iBrushInstance->EditorOverrides[UOdysseyBrushOptionsOverrides::StaticClass()]);
    if (brushOptionsOverrides)
    {
        if (brushOptionsOverrides->bOverride_Size)
            BrushOptions->SetSize(brushOptionsOverrides->Size);
        if (brushOptionsOverrides->bOverride_Flow)
            BrushOptions->SetFlow(brushOptionsOverrides->Flow);
    }

    UOdysseyPainterEditorRasterDrawingToolOverrides* toolOverrides = Cast<UOdysseyPainterEditorRasterDrawingToolOverrides>(iBrushInstance->EditorOverrides[UOdysseyPainterEditorRasterDrawingToolOverrides::StaticClass()]);
    if (toolOverrides)
    {
        if (toolOverrides->bOverride_Shape)
        {
            Shapes.SetActiveShapeType(toolOverrides->Shape);
        }

        if (toolOverrides->bOverride_SubPixel)
            SubPixel = toolOverrides->SubPixel;
    }

    //PATCH: Use Step / AdaptativeStep / InterpolationType from FreehandShapeOverrides
    //But we should have a RasterDrawingToolOverrides class
    const UOdysseyFreehandShapeOverrides* freehandShapeOverrides = Cast<const UOdysseyFreehandShapeOverrides>(iBrushInstance->EditorOverrides[UOdysseyFreehandShapeOverrides::StaticClass()]);
    if (freehandShapeOverrides)
    {
        if (freehandShapeOverrides->bOverride_Step)
            Step = freehandShapeOverrides->Step;
        if (freehandShapeOverrides->bOverride_AdaptativeStep)
            AdaptativeStep = freehandShapeOverrides->AdaptativeStep;
        if (freehandShapeOverrides->bOverride_InterpolationType)
            InterpolationType = freehandShapeOverrides->InterpolationType;
    }

    Shapes.GetActiveShape()->ApplyOverrides(iBrushInstance->EditorOverrides);
}

//--------------------------------------------------------------------------------------
//-------------------------------------------------------------------- UObject Overrides

void
UOdysseyPainterEditorRasterDrawingTool::BrushChanged()
{
    RecreateBrushInstance(true);
}

void
UOdysseyPainterEditorRasterDrawingTool::ConfigureBrushInstance(UOdysseyBrushAssetBase* iBrushInstance)
{
    iBrushInstance->SetBrushOptions(BrushOptions); //Share BrushOptions between every selected brushes
    //Set BrushContexts
    iBrushInstance->SetContexts(mBrushContexts); //Set the brush context so that context nodes can be used
    iBrushInstance->SetBlock(mPaintEngine.GetPaintBlock());
}

void
UOdysseyPainterEditorRasterDrawingTool::OnBlueprintReinstanced(const FCoreUObjectDelegates::FReplacementObjectMap& iObjectMap)
{
    TArray<UObject*> newObjects;
    iObjectMap.GenerateValueArray(newObjects);
    if (BrushInstance && newObjects.Contains(BrushInstance))
    {
        if (IsActivated())
        {
            ApplyOverrides(BrushInstance);
            ConfigureBrushInstance(BrushInstance);
            BrushInstance->ExecuteSelected();
            BrushInstance->ExecuteStateChanged();
        }
        else
        {
            DestroyBrushInstance();
        }
    }
}

void UOdysseyPainterEditorRasterDrawingTool::PropertyChanged(const FName& iPropertyName, const FName& iMemberPropertyName, bool iIsInteractive)
{
    Super::PropertyChanged(iPropertyName);

    if (iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, Brush))
        BrushChanged();
}

void
UOdysseyPainterEditorRasterDrawingTool::PostPropertyChanged(const FName& iPropertyName, bool iIsInteractive)
{
    Super::PostPropertyChanged(iPropertyName, iIsInteractive);

    if (iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorRasterDrawingTool, BrushInstance))
        return;

    if ( BrushInstance )
    {
        BrushInstance->ExecuteStateChanged();
    }
}

TOptional<FMouseCursor> UOdysseyPainterEditorRasterDrawingTool::GetMouseCursorOverride() const
{
    FOdysseyMediaProvider mediaProvider = GetEditor()->GetCurrentMediaProvider();
    if( mediaProvider.IsLocked() )
        return FMouseCursor( EMouseCursor::SlashedCircle );

    return Super::GetMouseCursorOverride();
}

FText
UOdysseyPainterEditorRasterDrawingTool::GetTooltip() const
{
    return LOCTEXT("raster-drawing-tool.tooltip", "Drawing Tool");
}

void
UOdysseyPainterEditorRasterDrawingTool::OnRasterSelectionChanged()
{
    TObjectPtr<UOdysseyPainterEditorRasterSelection> rasterSelection = GetEditor()->RasterSelection();
    if (rasterSelection->IsEmpty())
    {
        mPaintEngine.SetMaskBlock(nullptr);
    }
    else
    {
        mPaintEngine.SetMaskBlock(rasterSelection->GetBlock());
    }
}

void
UOdysseyPainterEditorRasterDrawingTool::OnShapeBegin()
{
    mTransaction = MakeShared<FScopedTransaction>(LOCTEXT("raster-drawing-tool.transaction.paint-stroke", "Paint Stroke"));
}

void
UOdysseyPainterEditorRasterDrawingTool::OnShapeInteractive(const TArray<FOdysseyPoint>& iPoints)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::OnShapeInteractive);
    if ( !Shapes.GetActiveShape()->IsProgressive() )
        return;

    for (const FOdysseyPoint& point : iPoints)
    {
        TArray<FOdysseyPoint> interpolatedPoints = InterpolateTo(point);

        if (interpolatedPoints.IsEmpty())
            continue;

        if (mIsFirstPoint)
        {
            BeginStroke();
            mIsFirstPoint = false;
        }

        if (interpolatedPoints.IsEmpty())
            continue;

        StrokeTo(interpolatedPoints);
    }
}

void
UOdysseyPainterEditorRasterDrawingTool::OnShapeCommit(const TArray<FOdysseyPoint>& iPoints, bool iReset)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::OnShapeCommit);
    if (iReset)
    {
        //Finish pending work
        Flush();

        //Stop the brush stroke process
        //We don't need it to finish, as we will start over
        BrushInstance->StrokeAbort();

        //Discard the stroke, keep the edit to draw it again
        mPaintEngine.DiscardStroke();

        //Reset the interpolation process
        ResetInterpolation();

        mIsFirstPoint = true;

        for (const FOdysseyPoint& point : iPoints)
        {
            TArray<FOdysseyPoint> interpolatedPoints = InterpolateTo(point);

            if ( interpolatedPoints.IsEmpty() )
                continue;

            if ( mIsFirstPoint )
            {
                BeginStroke();
                mIsFirstPoint = false;
            }

            if ( interpolatedPoints.IsEmpty() )
                continue;

            StrokeTo(interpolatedPoints);
        }
    }

    StrokeEnd();

    Flush();
    Commit();
    mTransaction = nullptr; //Finish the undo transaction

    mIsFirstPoint = true;
    ResetInterpolation();
}

void
UOdysseyPainterEditorRasterDrawingTool::OnShapeAbort()
{
    ResetInterpolation();

    Flush(); //Finish pending work

    BrushInstance->StrokeAbort(); //Stop stroke process
    mIsFirstPoint = true;
    //Reset the PaintEngine as if didn't draw on it
    mPaintEngine.EndEdit();
    //The brush must not keep the freed paint block alive; the next stroke gives it a new one
    BrushInstance->SetBlock(nullptr);

    if(mTransaction)
        mTransaction->Cancel();
    mTransaction = nullptr; //Finish the undo transaction
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------- Internal - Interpolation

TArray<FOdysseyPoint>
UOdysseyPainterEditorRasterDrawingTool::InterpolateTo(const FOdysseyPoint& iPoint)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyPainterEditorRasterDrawingTool::InterpolateTo);
    if (!mInterpolator)
    {
        if (Shapes.GetActiveShapeType() == EOdysseyShapeType::kFreehand )
        {
            switch(InterpolationType)
            {
                case EOdysseyInterpolationType::kCatmullRom: mInterpolator = MakeShared<FOdysseyInterpolationCatmullRom>(); break;
                case EOdysseyInterpolationType::kBezier: mInterpolator = MakeShared<FOdysseyInterpolationBezier>(); break;
                case EOdysseyInterpolationType::kLine: mInterpolator = MakeShared<FOdysseyInterpolationLine>(); break;

                default: break;
            }
        }
        else
        {
            mInterpolator = MakeShared<FOdysseyInterpolationLine>();
        }

        if (AdaptativeStep)
        {
            mInterpolator->SetStep( FMath::Max( 1.f, AdaptShapeStep(Step) ) );
        }
        else
        {
            mInterpolator->SetStep(Step);
        }

        mInterpolator->AddPoint( iPoint );
        mLastPoint = iPoint;
        return { iPoint };
    }

    mInterpolator->AddPoint( iPoint );

    TArray<FOdysseyPoint> newPoints = mInterpolator->ComputePoints();

    for( int i = 0; i < newPoints.Num(); ++i )
    {
        newPoints[i].ComputeRelativeParameters(mLastPoint, true);
        mLastPoint = newPoints[i];
    }

    return newPoints;
}

void
UOdysseyPainterEditorRasterDrawingTool::ResetInterpolation()
{
    mInterpolator = nullptr;
    mLastPoint = FOdysseyPoint();
}

void
UOdysseyPainterEditorRasterDrawingTool::RegisterDetailCustomization()
{
    FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");

    // Custom detail views
    PropertyModule.RegisterCustomClassLayout( UOdysseyPainterEditorRasterDrawingTool::StaticClass()->GetFName()
                                            , FOnGetDetailCustomizationInstance::CreateLambda(
                                                  []()
                                                  {
                                                      return MakeShareable( new FOdysseyPainterEditorRasterDrawingToolCustomization() );
                                                  } ) );
}

void
UOdysseyPainterEditorRasterDrawingTool::UnregisterDetailCustomization()
{
    FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
    PropertyModule.UnregisterCustomPropertyTypeLayout( UOdysseyPainterEditorRasterDrawingTool::StaticClass()->GetFName() );
}

#undef LOCTEXT_NAMESPACE
