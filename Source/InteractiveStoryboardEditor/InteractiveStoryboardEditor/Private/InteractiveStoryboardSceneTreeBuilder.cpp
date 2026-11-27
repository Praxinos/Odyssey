// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardSceneTreeBuilder.h"

#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardScene.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

namespace
{

/** Construct a widget in the tree of a blueprint, and register it as a blueprint variable. */
template<typename WidgetT>
WidgetT*
ConstructSceneWidget( UWidgetBlueprint& Blueprint, const TCHAR* Name )
{
    WidgetT* Widget = Blueprint.WidgetTree->ConstructWidget<WidgetT>( WidgetT::StaticClass(), FName( Name ) );
    Blueprint.OnVariableAdded( Widget->GetFName() );

    return Widget;
}

/** Set a slot of an overlay to fill it without padding. */
void
FillOverlaySlot( UOverlaySlot* Slot )
{
    if( !Slot )
        return;

    Slot->SetPadding( FMargin( 0.f ) );
    Slot->SetHorizontalAlignment( HAlign_Fill );
    Slot->SetVerticalAlignment( VAlign_Fill );
}

} // namespace

bool
BuildDefaultSceneWidgetTree( UWidgetBlueprint& Blueprint )
{
    UWidgetTree* WidgetTree = Blueprint.WidgetTree;
    if( !WidgetTree )
        return false;

    // A parent Widget Blueprint already owns the tree, which is inherited
    if( const UWidgetBlueprintGeneratedClass* ParentBlueprintClass = Cast<UWidgetBlueprintGeneratedClass>( Blueprint.ParentClass ) )
    {
        if( ParentBlueprintClass->FindWidgetTreeOwningClass() )
            return false;
    }

    // Keep any existing hierarchy, but replace the empty default root panel
    if( UWidget* RootWidget = WidgetTree->RootWidget )
    {
        const UPanelWidget* RootPanel = Cast<UPanelWidget>( RootWidget );
        if( !RootPanel || RootPanel->GetChildrenCount() > 0 )
            return false;

        WidgetTree->RemoveWidget( RootWidget );
        Blueprint.OnVariableRemoved( RootWidget->GetFName() );

        // Move the removed root out of the blueprint, so it is not saved with it
        RootWidget->Rename( nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional );
        RootWidget->MarkAsGarbage();
    }

    // Border: colored background around the scene
    UBorder* Border = ConstructSceneWidget<UBorder>( Blueprint, SceneWidgetNames::Border );
    Border->SetBrushColor( FLinearColor::Black );
    Border->SetPadding( FMargin( 0.f ) );
    Border->SetHorizontalAlignment( HAlign_Fill );
    Border->SetVerticalAlignment( VAlign_Fill );
    WidgetTree->RootWidget = Border;

    // Scale box: fit the scene into the available space
    // (the padding of scale box slots is not used anymore since UE 5.1)
    UScaleBox* ScaleBox = ConstructSceneWidget<UScaleBox>( Blueprint, SceneWidgetNames::ScaleBox );
    Border->SetContent( ScaleBox );

    // Overlay: centered, sized by the background image
    UOverlay* Overlay = ConstructSceneWidget<UOverlay>( Blueprint, SceneWidgetNames::Overlay );
    if( UScaleBoxSlot* OverlaySlot = Cast<UScaleBoxSlot>( ScaleBox->AddChild( Overlay ) ) )
    {
        OverlaySlot->SetHorizontalAlignment( HAlign_Center );
        OverlaySlot->SetVerticalAlignment( VAlign_Center );
    }

    // Image: background texture of the scene
    UImage* Image = ConstructSceneWidget<UImage>( Blueprint, SceneWidgetNames::Image );
    FillOverlaySlot( Overlay->AddChildToOverlay( Image ) );

    // Canvas: free placement of the widgets of the scene, over the background
    UCanvasPanel* Canvas = ConstructSceneWidget<UCanvasPanel>( Blueprint, SceneWidgetNames::Canvas );
    FillOverlaySlot( Overlay->AddChildToOverlay( Canvas ) );

    return true;
}

} // namespace InteractiveStoryboard
} // namespace Odyssey
