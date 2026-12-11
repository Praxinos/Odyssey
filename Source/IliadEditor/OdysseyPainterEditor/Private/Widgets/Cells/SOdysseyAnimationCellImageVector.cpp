// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "SOdysseyAnimationCellImageVector.h"

#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyPainterEditorSettings.h"
#include "SOdysseyAnimationCellThumbnail.h"

namespace
{
    static TStrongObjectPtr<UTexture2D> sVectorCheckerboardTexture;
    static FColor sVectorCheckerboardColorOne = FColor( EForceInit::ForceInit );
    static FColor sVectorCheckerboardColorTwo = FColor( EForceInit::ForceInit );
};

SOdysseyAnimationCellImageVector::~SOdysseyAnimationCellImageVector()
{
    UOdysseyPainterEditorSettings* settings = GetMutableDefault<UOdysseyPainterEditorSettings>();
    settings->GetOnCheckerColorChanged().RemoveAll( this );
    settings->GetOnCheckerSizeChanged().RemoveAll( this );
}

void
SOdysseyAnimationCellImageVector::Construct(const FArguments& iArgs, UOdysseyAnimationCellImageVector* iCell)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(SOdysseyAnimationCellImageVector::Construct);
    mShowContent = iArgs._ShowContent;

    if (!iCell)
        return;

    //---

    UOdysseyPainterEditorSettings* settings = GetMutableDefault<UOdysseyPainterEditorSettings>();
    settings->GetOnCheckerColorChanged().AddSP( this, &SOdysseyAnimationCellImageVector::CreateCheckerboardTexture );
    settings->GetOnCheckerSizeChanged().AddSP( this, &SOdysseyAnimationCellImageVector::CreateCheckerboardTexture );

    CreateCheckerboardTexture();

    //---

    ChildSlot
    .VAlign(VAlign_Center)
    .HAlign(HAlign_Left)
    [
        SNew(SHorizontalBox)
        .Clipping(EWidgetClipping::ClipToBoundsAlways)
        .Visibility(this, &SOdysseyAnimationCellImageVector::GetContentVisibility)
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
SOdysseyAnimationCellImageVector::CreateCheckerboardTexture()
{
    const UOdysseyPainterEditorSettings& settings = *GetDefault< UOdysseyPainterEditorSettings >();
    if( !sVectorCheckerboardTexture
        || sVectorCheckerboardColorOne != settings.GetCheckerColorOne()
        || sVectorCheckerboardColorTwo != settings.GetCheckerColorTwo()
        )
    {
        sVectorCheckerboardTexture = TStrongObjectPtr<UTexture2D>( FImageUtils::CreateCheckerboardTexture( settings.GetCheckerColorOne(), settings.GetCheckerColorTwo(), 16 ) );
        sVectorCheckerboardColorOne = settings.GetCheckerColorOne();
        sVectorCheckerboardColorTwo = settings.GetCheckerColorTwo();
    }

    //---

    if( !mCheckerboardBrush )
        mCheckerboardBrush = new FSlateImageBrush( sVectorCheckerboardTexture.Get(), FVector2D( sVectorCheckerboardTexture->GetSurfaceWidth(), sVectorCheckerboardTexture->GetSurfaceHeight() ), FSlateColor( FLinearColor::White ), ESlateBrushTileType::Both );

    mCheckerboardBrush->SetResourceObject( sVectorCheckerboardTexture.Get() );
}

EVisibility
SOdysseyAnimationCellImageVector::GetContentVisibility() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(SOdysseyAnimationCellImageVector::GetContentVisibility);
    return mShowContent.Get() ? EVisibility::Visible : EVisibility::Collapsed;
}
