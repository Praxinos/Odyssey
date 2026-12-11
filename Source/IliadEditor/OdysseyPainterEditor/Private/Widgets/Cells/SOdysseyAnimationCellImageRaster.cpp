// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "SOdysseyAnimationCellImageRaster.h"

#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyPainterEditorSettings.h"
#include "SOdysseyAnimationCellThumbnail.h"

namespace
{
    static TStrongObjectPtr<UTexture2D> sRasterCheckerboardTexture;
    static FColor sRasterCheckerboardColorOne = FColor( EForceInit::ForceInit );
    static FColor sRasterCheckerboardColorTwo = FColor( EForceInit::ForceInit );
};

SOdysseyAnimationCellImageRaster::~SOdysseyAnimationCellImageRaster()
{
    UOdysseyPainterEditorSettings* settings = GetMutableDefault<UOdysseyPainterEditorSettings>();
    settings->GetOnCheckerColorChanged().RemoveAll( this );
    settings->GetOnCheckerSizeChanged().RemoveAll( this );
}

void
SOdysseyAnimationCellImageRaster::Construct(const FArguments& iArgs, UOdysseyAnimationCellImageRaster* iCell)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(SOdysseyAnimationCellImageRaster::Construct);
    mShowContent = iArgs._ShowContent;

    if (!iCell)
        return;

    //---

    UOdysseyPainterEditorSettings* settings = GetMutableDefault<UOdysseyPainterEditorSettings>();
    settings->GetOnCheckerColorChanged().AddSP( this, &SOdysseyAnimationCellImageRaster::CreateCheckerboardTexture );
    settings->GetOnCheckerSizeChanged().AddSP( this, &SOdysseyAnimationCellImageRaster::CreateCheckerboardTexture );

    CreateCheckerboardTexture();

    //---

    ChildSlot
    .VAlign(VAlign_Center)
    .HAlign(HAlign_Left)
    [
        SNew(SHorizontalBox)
        .Clipping(EWidgetClipping::ClipToBoundsAlways)
        .Visibility(this, &SOdysseyAnimationCellImageRaster::GetContentVisibility)
        + SHorizontalBox::Slot()
        .AutoWidth()
        [
            SNew( SOverlay )
            + SOverlay::Slot()
            [
                SNew( SImage )
                .Image( mCheckerboardBrush )
            ]
            + SOverlay::Slot()
            [
                SNew( SOdysseyAnimationCellThumbnail, iCell )
            ]
        ]
    ];
}

void
SOdysseyAnimationCellImageRaster::CreateCheckerboardTexture()
{
    const UOdysseyPainterEditorSettings& settings = *GetDefault< UOdysseyPainterEditorSettings >();
    if( !sRasterCheckerboardTexture
        || sRasterCheckerboardColorOne != settings.GetCheckerColorOne()
        || sRasterCheckerboardColorTwo != settings.GetCheckerColorTwo()
        )
    {
        sRasterCheckerboardTexture = TStrongObjectPtr<UTexture2D>( FImageUtils::CreateCheckerboardTexture( settings.GetCheckerColorOne(), settings.GetCheckerColorTwo(), 16 ) );
        sRasterCheckerboardColorOne = settings.GetCheckerColorOne();
        sRasterCheckerboardColorTwo = settings.GetCheckerColorTwo();
    }

    //---

    if( !mCheckerboardBrush )
        mCheckerboardBrush = new FSlateImageBrush( sRasterCheckerboardTexture.Get(), FVector2D( sRasterCheckerboardTexture->GetSurfaceWidth(), sRasterCheckerboardTexture->GetSurfaceHeight() ), FSlateColor( FLinearColor::White ), ESlateBrushTileType::Both );

    mCheckerboardBrush->SetResourceObject( sRasterCheckerboardTexture.Get() );
}

EVisibility
SOdysseyAnimationCellImageRaster::GetContentVisibility() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(SOdysseyAnimationCellImageRaster::GetContentVisibility);
    return mShowContent.Get() ? EVisibility::Visible : EVisibility::Collapsed;
}
