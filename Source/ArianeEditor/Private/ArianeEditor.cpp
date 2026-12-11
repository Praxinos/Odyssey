// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// ArianeEditor headers
#include "ArianeEditor.h"
#include "ArianeEditorModule.h"
#include "ArianeEditorCommands.h"
#include "ArianeEditorStyle.h"
#include "ArianeEditorTool.h"
#include "ArianeEditorUserSettings.h"
#include "ArianeEditorViewportToolkit.h"
#include "ArianeEditorColorSelectorTab.h"
#include "ArianeEditorLayerStackTab.h"
#include "ArianeEditorSceneTreeViewTab.h"
#include "PathEditTool/ArianeEditorPathEditTool.h"
#include "PathEditTool/ArianeEditorPathEditToolBuilder.h"
#include "PathPushTool/ArianeEditorPathPushTool.h"
#include "PathPushTool/ArianeEditorPathPushToolBuilder.h"
#include "PathDrawingTool/ArianeEditorPathDrawingTool.h"
#include "PathDrawingTool/ArianeEditorPathDrawingToolBuilder.h"
#include "PrimitiveDrawingTool/ArianeEditorPrimitiveDrawingTool.h"
#include "PrimitiveDrawingTool/ArianeEditorPrimitiveDrawingToolBuilder.h"
#include "EraserTool/ArianeEditorEraserTool.h"
#include "EraserTool/ArianeEditorEraserToolBuilder.h"
#include "PaintBucketTool/ArianeEditorPaintBucketTool.h"
#include "PaintBucketTool/ArianeEditorPaintBucketToolBuilder.h"
#include "LayerTransformTool/ArianeEditorLayerTransformTool.h"
#include "LayerTransformTool/ArianeEditorLayerTransformToolBuilder.h"
#include "UVMappingTool/ArianeEditorUVMappingTool.h"
#include "UVMappingTool/ArianeEditorUVMappingToolBuilder.h"
// Ariane headers
#include "ArianePrimitive.h"
#include "ArianeGroup.h"
#include "ArianePainting3DComponent.h"
#include "ArianeLayerStack.h"
#include "ArianeDrawing.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerFolder.h"
#include "ArianePainting3DActor.h"
// Unreal
#include "ToolMenus.h"
#include "Editor.h"
#include "Toolkits/BaseToolkit.h"
#include "UObject/Object.h"
#include "EdMode.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "FileHelpers.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Selection.h"
#include "EditorModeManager.h"
#include "Tools/EdModeInteractiveToolsContext.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Colors/SColorPicker.h"

#define LOCTEXT_NAMESPACE "ArianeEditor"


FArianeClipboard&
FArianeEditor::GetClipboard()
{
    return GEditor->GetEditorSubsystem<UArianeEditorSubsystem>()->Clipboard;
}

FArianeEditor::~FArianeEditor()
{
    USelection::SelectionChangedEvent.RemoveAll( this );
    GEngine->OnLevelActorDeleted().RemoveAll( this );
}

FArianeEditor::FArianeEditor( FArianeEditorViewportToolkit* iToolkit )
    : Toolkit( iToolkit )
    , Name("ArianeEditor")
    , ColorType ( EOdysseyPainterEditorColorType::Raw )
    , DrawingOrigin ( EArianeDrawingOrigin::Layer )
    , bShowGrid(true)
{
    HUDDrawingFlags.Mode = FArianeEditorHUD::EMode::Object;
    // Drawing from the view in the view orientation starts away from the camera
    ViewSettings.DistanceToPlaneView = 250.0f;
    GetToolManager()->ConfigureChangeTrackingMode(EToolChangeTrackingMode::NoChangeTracking);
}

const FArianeEditorHUD::FDrawingFlags&
FArianeEditor::GetHUDDrawingFlags()
{
    return HUDDrawingFlags;
}

bool
FArianeEditor::IsSequencerPlaying() const
{
    return FModuleManager::GetModuleChecked<FArianeEditorModule>( "ArianeEditor" ).IsSequencerPlaying();
}

void
FArianeEditor::PostInit()
{
    // Set the CurrentPainting3DComponent
    // It will also trigger an event which will allow our widget to refresh at start
    OnEditorSelectionChanged( GEditor->GetSelectedActors() );

    // Component selection is managed by ArianeEditor in order to emulate a Pre/Post Selection event behavior
    USelection::SelectionChangedEvent.AddRaw( this, &FArianeEditor::OnEditorSelectionChanged );
    GEngine->OnLevelActorDeleted().AddRaw( this, &FArianeEditor::OnLevelActorDeleted );
}

FArianeEditorViewportToolkit*
FArianeEditor::GetToolkit()
{
    return Toolkit;
}

void
FArianeEditor::ExtendToolbarSaveAssetButton( UToolMenu* iToolMenu )
{
    FToolMenuSection& assetSection = iToolMenu->AddSection("Asset");

    assetSection.AddEntry(
        FToolMenuEntry::InitToolBarButton(
            NAME_None,
            FUIAction(
                FExecuteAction::CreateLambda(
                    [this]()
                    {
                        FEditorFileUtils::SaveMap( GetWorld(), GetWorld()->GetPathName() );
                    }
                )
            ),
            FText(),
            LOCTEXT("top-tab.save-asset", "Saves the painted asset"),
            FSlateIcon("OdysseyStyle", "PainterEditor.TopBar.Save32"),
            EUserInterfaceActionType::Button
        )
    );
}

EArianeDrawingCoordinateSystem
FArianeEditor::GetDrawingCoordinateSystem()
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();
    // Surface has no coordinate system: same default as the settings
    EArianeDrawingCoordinateSystem CurrentDrawingCoordinateSystem = EArianeDrawingCoordinateSystem::Layer;

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        CurrentDrawingCoordinateSystem = VectorLayer->GetDrawingCoordinateSystem();
    }
    else
    {
        FArianeDrawingOriginSettings* Settings = GetCurrentDrawingOriginSettings();

        if( Settings != nullptr )
        {
            CurrentDrawingCoordinateSystem = Settings->DrawingCoordinateSystem;
        }
    }

    return CurrentDrawingCoordinateSystem;
}

bool FArianeEditor::GetShowGrid() const
{
    return bShowGrid;
}

UArianeLayerVector*
FArianeEditor::GetCurrentVectorLayer()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        return Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());
    }

    return nullptr;
}

void
FArianeEditor::SetDrawingDistanceToPlane( float InDrawingDistanceToPlane )
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        VectorLayer->SetDrawingDistanceToPlane( InDrawingDistanceToPlane );
    }
    else
    {
        FArianeDrawingOriginSettings* Settings = GetCurrentDrawingOriginSettings();

        if( Settings != nullptr )
        {
            Settings->GetDistanceToPlane() = InDrawingDistanceToPlane;
        }
    }
}

float
FArianeEditor::GetDrawingDistanceToPlane()
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();
    // Surface has no plane, hence no distance
    float CurrentDrawingDistanceToPlane = 0.0f;

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        CurrentDrawingDistanceToPlane = VectorLayer->GetDrawingDistanceToPlane();
    }
    else
    {
        FArianeDrawingOriginSettings* Settings = GetCurrentDrawingOriginSettings();

        if( Settings != nullptr )
        {
            CurrentDrawingDistanceToPlane = Settings->GetDistanceToPlane();
        }
    }

    // should not de reached anyways
    return CurrentDrawingDistanceToPlane;
}

void
FArianeEditor::SetDrawingOrigin( EArianeDrawingOrigin InDrawingOrigin )
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        VectorLayer->SetDrawingOrigin( InDrawingOrigin );
    }
    else
    {
        DrawingOrigin = InDrawingOrigin;
    }
}

EArianeDrawingOrigin
FArianeEditor::GetDrawingOrigin()
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();
    EArianeDrawingOrigin CurrentOrigin = DrawingOrigin;

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        CurrentOrigin = VectorLayer->GetDrawingOrigin();
    }

    // should not de reached anyways
    return CurrentOrigin;
}

void
FArianeEditor::SetDrawingOrientation( EArianeDrawingOrientation InDrawingOrientation )
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        VectorLayer->SetDrawingOrientation( InDrawingOrientation );
    }
    else
    {
        FArianeDrawingOriginSettings* Settings = GetCurrentDrawingOriginSettings();

        if( Settings != nullptr )
        {
            Settings->DrawingOrientation = InDrawingOrientation;
        }
    }
}

EArianeDrawingOrientation
FArianeEditor::GetDrawingOrientation()
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();
    // Surface has no orientation: same default as the settings
    EArianeDrawingOrientation CurrentDrawingOrientation = EArianeDrawingOrientation::View;

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        CurrentDrawingOrientation = VectorLayer->GetDrawingOrientation();
    }
    else
    {
        FArianeDrawingOriginSettings* Settings = GetCurrentDrawingOriginSettings();

        if( Settings != nullptr )
        {
            CurrentDrawingOrientation = Settings->DrawingOrientation;
        }
    }

    // should not de reached anyways
    return CurrentDrawingOrientation;
}

FArianeDrawingOriginSettings*
FArianeEditor::GetCurrentDrawingOriginSettings()
{
    switch( DrawingOrigin )
    {
        case EArianeDrawingOrigin::Layer:
        {
            return &LayerSettings;
        }
        case EArianeDrawingOrigin::View:
        {
            return &ViewSettings;
        }

        case EArianeDrawingOrigin::Surface:
        {
            // Drawing on a surface has no plane
            return nullptr;
        }
    }
    return nullptr;
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingCoordinateSystemMenu( const FText& InLabel )
{
    TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);

    if( InLabel.IsEmpty() == false )
    {
        Box->AddSlot()
            .AutoWidth()
            .VAlign( VAlign_Center )
            .Padding( FMargin( 0, 0, 6, 0 ) )
            [
                SNew(STextBlock).Text( InLabel )
            ];
    }

    Box->AddSlot()
        .AutoWidth()
        .VAlign( VAlign_Center )
        [
            SNew(SComboButton)
            // Flat look, like the other toolbar buttons
            .ComboButtonStyle( &FAppStyle::Get().GetWidgetStyle<FComboButtonStyle>( "SimpleComboButton" ) )
            .ToolTipText( LOCTEXT("ariane-editor.coordinate-system.tooltip", "Coordinate system") )
            // Built each time the drop-down opens
            .OnGetMenuContent( FOnGetContent::CreateSP( this, &FArianeEditor::CreateDrawingCoordinateSystemMenuContent ) )
            .ButtonContent()
            [
                SNew(SImage)
                .Image_Lambda( [this]{ return GetDrawingCoordinateSystemIcon( GetDrawingCoordinateSystem() ).GetIcon(); } )
            ]
        ];

    return Box;
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingCoordinateSystemMenuContent()
{
    FMenuBuilder Menu( true, nullptr );

    Menu.BeginSection("DrawingCoordinateSystem");
    {
        // RadioButton: a dot is drawn in front of the entry whose IsActionChecked returns true
        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.coordinate-system.World.label", "World")
          , LOCTEXT("ariane-editor.coordinate-system.World.tooltip", "Use the world coordinate system")
          , GetDrawingCoordinateSystemIcon( EArianeDrawingCoordinateSystem::World )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingCoordinateSystem, EArianeDrawingCoordinateSystem::World )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingCoordinateSystem() == EArianeDrawingCoordinateSystem::World; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.coordinate-system.Layer.label", "Layer")
          , LOCTEXT("ariane-editor.coordinate-system.Layer.tooltip", "Use the coordinate system of the layer")
          , GetDrawingCoordinateSystemIcon( EArianeDrawingCoordinateSystem::Layer )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingCoordinateSystem, EArianeDrawingCoordinateSystem::Layer )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingCoordinateSystem() == EArianeDrawingCoordinateSystem::Layer; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.coordinate-system.CommonGroup.label", "Common Group")
          , LOCTEXT("ariane-editor.coordinate-system.CommonGroup.tooltip", "Use the coordinate system of the common group of the selection")
          , GetDrawingCoordinateSystemIcon( EArianeDrawingCoordinateSystem::CommonGroup )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingCoordinateSystem, EArianeDrawingCoordinateSystem::CommonGroup )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingCoordinateSystem() == EArianeDrawingCoordinateSystem::CommonGroup; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.coordinate-system.Object.label", "Object")
          , LOCTEXT("ariane-editor.coordinate-system.Object.tooltip", "Use the coordinate system of each object")
          , GetDrawingCoordinateSystemIcon( EArianeDrawingCoordinateSystem::Object )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingCoordinateSystem, EArianeDrawingCoordinateSystem::Object )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingCoordinateSystem() == EArianeDrawingCoordinateSystem::Object; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );
    }
    Menu.EndSection();

    return Menu.MakeWidget();
}

// static
FSlateIcon
FArianeEditor::GetDrawingCoordinateSystemIcon( EArianeDrawingCoordinateSystem InDrawingCoordinateSystem )
{
    const FName StyleSetName = FArianeEditorStyle::Get().GetStyleSetName();

    switch( InDrawingCoordinateSystem )
    {
        case EArianeDrawingCoordinateSystem::Layer:
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingCoordinateSystem.Layer20" );
        }
        case EArianeDrawingCoordinateSystem::CommonGroup:
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingCoordinateSystem.CommonGroup20" );
        }
        case EArianeDrawingCoordinateSystem::Object:
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingCoordinateSystem.Object20" );
        }
        default: // World
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingCoordinateSystem.World20" );
        }
    }
}

void
FArianeEditor::SetDrawingCoordinateSystem( EArianeDrawingCoordinateSystem InDrawingCoordinateSystem )
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

    if( VectorLayer && VectorLayer->GetOverrideDrawingSettings() )
    {
        VectorLayer->SetDrawingCoordinateSystem( InDrawingCoordinateSystem );
    }
    else
    {
        FArianeDrawingOriginSettings* Settings = GetCurrentDrawingOriginSettings();

        if( Settings != nullptr )
        {
            Settings->DrawingCoordinateSystem = InDrawingCoordinateSystem;
        }
    }
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingOriginMenu( const FText& InLabel )
{
    TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);

    if( InLabel.IsEmpty() == false )
    {
        Box->AddSlot()
            .AutoWidth()
            .VAlign( VAlign_Center )
            .Padding( FMargin( 0, 0, 6, 0 ) )
            [
                SNew(STextBlock).Text( InLabel )
            ];
    }

    Box->AddSlot()
        .AutoWidth()
        .VAlign( VAlign_Center )
        [
            SNew(SComboButton)
            // Flat look, like the other toolbar buttons
            .ComboButtonStyle( &FAppStyle::Get().GetWidgetStyle<FComboButtonStyle>( "SimpleComboButton" ) )
            .ToolTipText( LOCTEXT("ariane-editor.drawing-origin.tooltip", "Drawing Origin") )
            // Built each time the drop-down opens
            .OnGetMenuContent( FOnGetContent::CreateSP( this, &FArianeEditor::CreateDrawingOriginMenuContent ) )
            .ButtonContent()
            [
                SNew(SImage)
                .Image_Lambda( [this]{ return GetDrawingOriginIcon( GetDrawingOrigin() ).GetIcon(); } )
            ]
        ];

    return Box;
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingOriginMenuContent()
{
    FMenuBuilder Menu( true, nullptr );

    Menu.BeginSection("DrawingOrigin");
    {
        // RadioButton: a dot is drawn in front of the entry whose IsActionChecked returns true
        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.drawing-origin.Layer.label", "Layer")
          , LOCTEXT("ariane-editor.drawing-origin.Layer.tooltip", "Draw relative to the layer")
          , GetDrawingOriginIcon( EArianeDrawingOrigin::Layer )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingOrigin, EArianeDrawingOrigin::Layer )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingOrigin() == EArianeDrawingOrigin::Layer; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.drawing-origin.View.label", "View")
          , LOCTEXT("ariane-editor.drawing-origin.View.tooltip", "Draw relative to the camera's view")
          , GetDrawingOriginIcon( EArianeDrawingOrigin::View )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingOrigin, EArianeDrawingOrigin::View )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingOrigin() == EArianeDrawingOrigin::View; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );
    }
    Menu.EndSection();

    return Menu.MakeWidget();
}

// static
FSlateIcon
FArianeEditor::GetDrawingOriginIcon( EArianeDrawingOrigin InDrawingOrigin )
{
    const FName StyleSetName = FArianeEditorStyle::Get().GetStyleSetName();

    switch( InDrawingOrigin )
    {
        case EArianeDrawingOrigin::View:
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrigin.View20" );
        }
        case EArianeDrawingOrigin::Surface:
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrigin.Surface20" );
        }
        default: // Layer
        {
            return FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrigin.Layer20" );
        }
    }
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingOrientationMenu( const FText& InLabel )
{
    TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);

    if( InLabel.IsEmpty() == false )
    {
        Box->AddSlot()
            .AutoWidth()
            .VAlign( VAlign_Center )
            .Padding( FMargin( 0, 0, 6, 0 ) )
            [
                SNew(STextBlock).Text( InLabel )
            ];
    }

    Box->AddSlot()
        .AutoWidth()
        .VAlign( VAlign_Center )
        [
            SNew(SComboButton)
            // Flat look, like the other toolbar buttons
            .ComboButtonStyle( &FAppStyle::Get().GetWidgetStyle<FComboButtonStyle>( "SimpleComboButton" ) )
            .ToolTipText( LOCTEXT("ariane-editor.drawing-orientation.tooltip", "Drawing Orientation") )
            // Built each time the drop-down opens
            .OnGetMenuContent( FOnGetContent::CreateSP( this, &FArianeEditor::CreateDrawingOrientationMenuContent ) )
            .ButtonContent()
            [
                SNew(SImage)
                .Image_Lambda( [this]{ return GetDrawingOrientationIcon( GetDrawingOrientation() ).GetIcon(); } )
            ]
        ];

    return Box;
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingOrientationMenuContent()
{
    const FName StyleSetName = FArianeEditorStyle::Get().GetStyleSetName();
    FMenuBuilder Menu( true, nullptr );

    Menu.BeginSection("DrawingOrientation");
    {
        // RadioButton: a dot is drawn in front of the entry whose IsActionChecked returns true
        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.drawing-orientation.View.label", "View")
          , LOCTEXT("ariane-editor.drawing-orientation.View.name", "Use View")
          , FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrientation.View20" )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingOrientation, EArianeDrawingOrientation::View )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingOrientation() == EArianeDrawingOrientation::View; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.drawing-orientation.LayerXY.label", "XY Plane")
          , LOCTEXT("ariane-editor.drawing-orientation.LayerXY.name", "Use XY Plane")
          , FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrientation.LayerXY20" )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingOrientation, EArianeDrawingOrientation::XY )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingOrientation() == EArianeDrawingOrientation::XY; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.drawing-orientation.LayerYZ.label", "YZ Plane")
          , LOCTEXT("ariane-editor.drawing-orientation.LayerYZ.name", "Use YZ Plane")
          , FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrientation.LayerYZ20" )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingOrientation, EArianeDrawingOrientation::YZ )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingOrientation() == EArianeDrawingOrientation::YZ; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );

        Menu.AddMenuEntry(
            LOCTEXT("ariane-editor.drawing-orientation.LayerZX.label", "ZX Plane")
          , LOCTEXT("ariane-editor.drawing-orientation.LayerZX.name", "Use ZX Plane")
          , FSlateIcon( StyleSetName, "ArianeEditor.DrawingOrientation.LayerZX20" )
          , FUIAction( FExecuteAction::CreateSP( this, &FArianeEditor::SetDrawingOrientation, EArianeDrawingOrientation::ZX )
                     , FCanExecuteAction()
                     , FIsActionChecked::CreateLambda( [this]{ return GetDrawingOrientation() == EArianeDrawingOrientation::ZX; } ) )
          , NAME_None
          , EUserInterfaceActionType::RadioButton );
    }
    Menu.EndSection();

    return Menu.MakeWidget();
}

// static
FSlateIcon
FArianeEditor::GetDrawingOrientationIcon( EArianeDrawingOrientation InDrawingOrientation )
{
    switch( InDrawingOrientation )
    {
        case EArianeDrawingOrientation::XY:
        {
            return FSlateIcon( FArianeEditorStyle::Get().GetStyleSetName(), "ArianeEditor.DrawingOrientation.LayerXY20" );
        }
        case EArianeDrawingOrientation::YZ:
        {
            return FSlateIcon( FArianeEditorStyle::Get().GetStyleSetName(), "ArianeEditor.DrawingOrientation.LayerYZ20" );
        }
        case EArianeDrawingOrientation::ZX:
        {
            return FSlateIcon( FArianeEditorStyle::Get().GetStyleSetName(), "ArianeEditor.DrawingOrientation.LayerZX20" );
        }
        default: // View
        {
            return FSlateIcon( FArianeEditorStyle::Get().GetStyleSetName(), "ArianeEditor.DrawingOrientation.View20" );
        }
    }
}

TSharedRef<SWidget>
FArianeEditor::CreateDrawingDistanceToPlaneSpinBox( const FText& InLabel )
{
    TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);

    if( InLabel.IsEmpty() == false )
    {
        Box->AddSlot()
            .AutoWidth()
            .VAlign( VAlign_Center )
            .Padding( FMargin( 0, 0, 6, 0 ) )
            [
                SNew(STextBlock).Text( InLabel )
            ];
    }

    Box->AddSlot()
        //.AutoWidth()
        .VAlign( VAlign_Center )
        [
            SNew(SSpinBox<float>)
            .Value_Lambda( [this]
                {
                    return GetDrawingDistanceToPlane();
                } )
            .OnValueChanged_Lambda( [this]( float NewValue )
                {
                    SetDrawingDistanceToPlane( NewValue );
                } )
        ];

    return Box;
}

bool
FArianeEditor::AreDrawingSettingsOverridden()
{
    UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

    return VectorLayer && VectorLayer->GetOverrideDrawingSettings();
}

TSharedRef<SWidget>
FArianeEditor::CreateOverriddenDrawingSettingsIcon()
{
    return SNew(SBox)
        .VAlign( VAlign_Center )
        .ToolTipText( LOCTEXT("ariane-editor.overridden-drawing-settings.tooltip",
                              "Yellow: the current layer overrides the drawing settings, they are saved in this layer only.\n"
                              "Gray: the editor drawing settings are used.") )
        [
            SNew(SImage)
            .Image_Lambda( [this]
                {
                    if( AreDrawingSettingsOverridden() )
                    {
                        return FArianeEditorStyle::Get().GetBrush( "ArianeEditor.DrawingSettings.LayerOverride16" );
                    }
                    return FAppStyle::Get().GetBrush( "DetailsView.OverrideNone" );
                } )
        ];
}

void
FArianeEditor::FillGridOptionsMenu( UToolMenu* iMenu )
{
    // The settings CDO lives as long as the editor, capturing the raw pointer is safe
    UArianeEditorUserSettings* Settings = UArianeEditorUserSettings::Get();

    FToolMenuSection& Section = iMenu->AddSection( "GridOptions", LOCTEXT("ariane-grid-options.section", "Grid") );

    Section.AddEntry( FToolMenuEntry::InitWidget(
        "GridSize",
        SNew(SBox)
        .WidthOverride( 100.0f )
        [
            SNew(SSpinBox<double>)
            .MinValue( 1.0 )
            .Delta( 10.0 )
            .Value_Lambda( [Settings]()
                {
                    return Settings->GetGridSize();
                } )
            .OnValueChanged_Raw( this, &FArianeEditor::OnGridSizeChanged )
            .OnValueCommitted_Raw( this, &FArianeEditor::OnGridSizeCommitted )
        ],
        LOCTEXT("ariane-grid-options.size", "Size") ) );

    Section.AddEntry( FToolMenuEntry::InitWidget(
        "GridOpacity",
        SNew(SBox)
        .WidthOverride( 100.0f )
        [
            // With both a Min and a Max, the spin box is drawn as a filled slider bar
            SNew(SSpinBox<double>)
            .MinValue( 0.0 )
            .MaxValue( 1.0 )
            .Delta( 0.01 )
            .Value_Lambda( [Settings]()
                {
                    return Settings->GetGridOpacity();
                } )
            .OnValueChanged_Raw( this, &FArianeEditor::OnGridOpacityChanged )
            .OnValueCommitted_Raw( this, &FArianeEditor::OnGridOpacityCommitted )
        ],
        LOCTEXT("ariane-grid-options.opacity", "Opacity") ) );

    // A menu entry rather than a widget: the whole row is clickable, like the other menu entries
    Section.AddEntry( FToolMenuEntry::InitMenuEntry(
        "GridLineColor",
        FUIAction( FExecuteAction::CreateRaw( this, &FArianeEditor::OnGridLineColorClicked ) ),
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        .FillWidth( 1.0f )
        .VAlign( VAlign_Center )
        .Padding( FMargin( 2.0f, 0.0f, 6.0f, 0.0f ) ) // same as the labels of the other menu entries
        [
            SNew(STextBlock)
            .Text( LOCTEXT("ariane-grid-options.line-color", "Line Color") )
        ]
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign( VAlign_Center )
        [
            SNew(SBox)
            .WidthOverride( 100.0f )
            .HeightOverride( 18.0f )
            [
                SNew(SColorBlock)
                // Opacity is a separate setting: the alpha of the color is meaningless here
                .AlphaDisplayMode( EColorBlockAlphaDisplayMode::Ignore )
                .Color_Lambda( [Settings]()
                    {
                        return Settings->GetGridLineColor();
                    } )
            ]
        ] ) );

    FToolMenuEntry WithBackgroundEntry = FToolMenuEntry::InitMenuEntry(
        "GridWithBackground",
        LOCTEXT("ariane-grid-options.with-background", "With Background"),
        LOCTEXT("ariane-grid-options.with-background.tooltip", "Draw a filled background behind the grid lines"),
        FSlateIcon(),
        FUIAction(
            FExecuteAction::CreateRaw( this, &FArianeEditor::OnGridWithBackgroundToggled ),
            FCanExecuteAction(),
            FIsActionChecked::CreateLambda( [Settings]()
                {
                    return Settings->GetGridWithBackground();
                } )
        ),
        EUserInterfaceActionType::ToggleButton
    );
    // Keep the menu open so the other grid options can be tweaked right after
    WithBackgroundEntry.bShouldCloseWindowAfterMenuSelection = false;
    Section.AddEntry( WithBackgroundEntry );

    // A menu entry rather than a widget: the menu greys the whole row, label included, when it can't execute
    Section.AddEntry( FToolMenuEntry::InitMenuEntry(
        "GridBackgroundColor",
        FUIAction(
            FExecuteAction::CreateRaw( this, &FArianeEditor::OnGridBackgroundColorClicked ),
            // The background color is meaningless without a background
            FCanExecuteAction::CreateLambda( [Settings]()
                {
                    return Settings->GetGridWithBackground();
                } )
        ),
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        .FillWidth( 1.0f )
        .VAlign( VAlign_Center )
        .Padding( FMargin( 2.0f, 0.0f, 6.0f, 0.0f ) ) // same as the labels of the other menu entries
        [
            SNew(STextBlock)
            .Text( LOCTEXT("ariane-grid-options.background-color", "Background Color") )
        ]
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign( VAlign_Center )
        [
            SNew(SBox)
            .WidthOverride( 100.0f )
            .HeightOverride( 18.0f )
            [
                SNew(SColorBlock)
                // Opacity is a separate setting: the alpha of the color is meaningless here
                .AlphaDisplayMode( EColorBlockAlphaDisplayMode::Ignore )
                .Color_Lambda( [Settings]()
                    {
                        return Settings->GetGridBackgroundColor();
                    } )
            ]
        ] ) );

    // Its own section: a separator keeps it apart from the settings it resets
    FToolMenuSection& ResetSection = iMenu->AddSection( "GridOptionsReset" );

    FToolMenuEntry ResetEntry = FToolMenuEntry::InitMenuEntry(
        "GridResetToDefaults",
        LOCTEXT("ariane-grid-options.reset", "Reset to Defaults"),
        LOCTEXT("ariane-grid-options.reset.tooltip", "Reset the grid size, opacity, colors and background to their default values"),
        FSlateIcon(),
        FUIAction( FExecuteAction::CreateRaw( this, &FArianeEditor::OnGridResetToDefaults ) )
    );
    // Keep the menu open so the reset values can be seen
    ResetEntry.bShouldCloseWindowAfterMenuSelection = false;
    ResetSection.AddEntry( ResetEntry );
}

void
FArianeEditor::OnGridResetToDefaults()
{
    UArianeEditorUserSettings* Settings = UArianeEditorUserSettings::Get();

    Settings->ResetGridToDefaults();
    Settings->SaveConfig();
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridWithBackgroundToggled()
{
    UArianeEditorUserSettings* Settings = UArianeEditorUserSettings::Get();

    Settings->SetGridWithBackground( Settings->GetGridWithBackground() == false );
    Settings->SaveConfig();
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridSizeChanged( double NewValue )
{
    UArianeEditorUserSettings::Get()->SetGridSize( NewValue );
    // The viewport is not realtime: redraw it so the grid follows the menu
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridSizeCommitted( double NewValue, ETextCommit::Type CommitType )
{
    UArianeEditorUserSettings* Settings = UArianeEditorUserSettings::Get();

    // Write the ini once, at the end of a drag or on Enter, not on every tick
    Settings->SetGridSize( NewValue );
    Settings->SaveConfig();
}

void
FArianeEditor::OnGridOpacityChanged( double NewValue )
{
    UArianeEditorUserSettings::Get()->SetGridOpacity( NewValue );
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridOpacityCommitted( double NewValue, ETextCommit::Type CommitType )
{
    UArianeEditorUserSettings* Settings = UArianeEditorUserSettings::Get();

    Settings->SetGridOpacity( NewValue );
    Settings->SaveConfig();
}

void
FArianeEditor::OnGridBackgroundColorClicked()
{
    FColorPickerArgs PickerArgs(
        UArianeEditorUserSettings::Get()->GetGridBackgroundColor(),
        FOnLinearColorValueChanged::CreateRaw( this, &FArianeEditor::OnGridBackgroundColorChanged ) );

    PickerArgs.OnColorPickerCancelled = FOnColorPickerCancelled::CreateRaw( this, &FArianeEditor::OnGridBackgroundColorPickerCancelled );
    PickerArgs.OnColorPickerWindowClosed = FOnWindowClosed::CreateRaw( this, &FArianeEditor::OnGridColorPickerClosed );

    OpenColorPicker( PickerArgs );
}

void
FArianeEditor::OnGridBackgroundColorChanged( FLinearColor NewColor )
{
    UArianeEditorUserSettings::Get()->SetGridBackgroundColor( NewColor );
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridBackgroundColorPickerCancelled( FLinearColor OriginalColor )
{
    // Cancel restores the color the picker was opened with
    UArianeEditorUserSettings::Get()->SetGridBackgroundColor( OriginalColor );
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridLineColorClicked()
{
    FColorPickerArgs PickerArgs(
        UArianeEditorUserSettings::Get()->GetGridLineColor(),
        FOnLinearColorValueChanged::CreateRaw( this, &FArianeEditor::OnGridLineColorChanged ) );

    PickerArgs.OnColorPickerCancelled = FOnColorPickerCancelled::CreateRaw( this, &FArianeEditor::OnGridLineColorPickerCancelled );
    PickerArgs.OnColorPickerWindowClosed = FOnWindowClosed::CreateRaw( this, &FArianeEditor::OnGridColorPickerClosed );

    OpenColorPicker( PickerArgs );
}

void
FArianeEditor::OnGridLineColorChanged( FLinearColor NewColor )
{
    UArianeEditorUserSettings::Get()->SetGridLineColor( NewColor );
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridLineColorPickerCancelled( FLinearColor OriginalColor )
{
    // Cancel restores the color the picker was opened with
    UArianeEditorUserSettings::Get()->SetGridLineColor( OriginalColor );
    GEditor->RedrawLevelEditingViewports( false );
}

void
FArianeEditor::OnGridColorPickerClosed( const TSharedRef<SWindow>& Window )
{
    // Save once when the picker closes rather than on every color change
    UArianeEditorUserSettings::Get()->SaveConfig();
}

void
FArianeEditor::ClearPainting3DComponents()
{
    UEditorActorSubsystem* editorActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();

    for( AActor* actor : editorActorSubsystem->GetSelectedLevelActors() )
    {
        UArianePainting3DComponent* Painting3DComponent = Cast<UArianePainting3DComponent>(actor->GetComponentByClass( UArianePainting3DComponent::StaticClass() ));

        if( Painting3DComponent )
        {
            for( UArianeLayer* SelectedLayer : Painting3DComponent->GetLayerStack()->GetSelectedLayers() )
            {
                 UArianeLayerVector* SelectedVectorLayer = Cast<UArianeLayerVector>(SelectedLayer);

                if( SelectedVectorLayer )
                {
                    if( GEditor->IsTransactionActive() )
                    {
                        SelectedVectorLayer->GetDrawing()->Modify();
                    }

                    SelectedVectorLayer->GetDrawing()->ResetHierarchy();
                }
            }

            Painting3DComponent->Update( false );
        }
    }
}

void
FArianeEditor::ExtendToolbarToolParameters( UToolMenu* iToolMenu )
{
    FToolMenuSection& undoRedoSection = iToolMenu->AddSection("UndoRedo");

    undoRedoSection.AddEntry(
        FToolMenuEntry::InitToolBarButton(
            "Undo",
            FUIAction(
                FExecuteAction::CreateLambda( [this]()
                                              {
                                                  GEditor->UndoTransaction(true);
                                              } )
            ),
            FText(),
            LOCTEXT("top-tab.undo", "Undo the previous action."),
            FSlateIcon("OdysseyStyle", "PainterEditor.TopBar.Undo32"),
            EUserInterfaceActionType::Button
        )
    );

    undoRedoSection.AddEntry(
        FToolMenuEntry::InitToolBarButton(
            "Redo",
            FUIAction(
                FExecuteAction::CreateLambda( [this]()
                                              {
                                                  GEditor->RedoTransaction();
                                              } )
            ),
            FText(),
            LOCTEXT("top-tab.redo", "Redo the next action."),
            FSlateIcon("OdysseyStyle", "PainterEditor.TopBar.Redo32"),
            EUserInterfaceActionType::Button
        )
    );

    FToolMenuSection& clearCanvasSection = iToolMenu->AddSection("ClearPainting3DActors");

    clearCanvasSection.AddEntry(
        FToolMenuEntry::InitToolBarButton(
            "ClearPainting3DActors",
            FUIAction(
                FExecuteAction::CreateLambda(
                    [this]()
                    {
                        GEditor->BeginTransaction(FText::FromString("Clear selected Painting3D actors"));

                        ClearPainting3DComponents();

                        GEditor->EndTransaction();
                    }
                )
            ),
            FText(),
            LOCTEXT("ariane-top-tab-.clear", "Clear selected Painting3D actors."),
            FSlateIcon("OdysseyStyle", "PainterEditor.TopBar.Clear32"),
            EUserInterfaceActionType::Button
        )
    );

    FToolMenuSection& showGridSection = iToolMenu->AddSection("ShowGrid");

    FToolMenuEntry ShowGridEntry = FToolMenuEntry::InitToolBarButton(
        "ShowGrid",
        FUIAction(
            FExecuteAction::CreateLambda(
                [this]()
                {
                    bShowGrid = !bShowGrid;
                }
            ),
            FCanExecuteAction(),
            FIsActionChecked::CreateLambda(
                [this]()
                {
                    return bShowGrid;
                }
            )
        ),
        FText(),
        LOCTEXT("ariane-show-grid-toggle", "Show Grid"),
        FSlateIcon("ArianeEditorStyle", "ArianeEditor.TopBar.Grid64"),
        EUserInterfaceActionType::ToggleButton
    );
    // Left half of a split button, like the Play button
    ShowGridEntry.StyleNameOverride = FName( "Toolbar.BackplateLeft" );
    showGridSection.AddEntry( ShowGridEntry );

    FToolMenuEntry GridOptionsEntry = FToolMenuEntry::InitComboButton(
        "GridOptions",
        FUIAction(),
        FNewToolMenuDelegate::CreateRaw( this, &FArianeEditor::FillGridOptionsMenu ),
        FText(),
        LOCTEXT("ariane-grid-options.tooltip", "Grid size, color and opacity")
    );
    // This style draws a vertical ellipsis instead of the combo arrow
    GridOptionsEntry.StyleNameOverride = FName( "Toolbar.BackplateRightCombo" );
    showGridSection.AddEntry( GridOptionsEntry );

    FToolMenuSection& DrawingOriginSection = iToolMenu->AddSection("DrawingOrigin");

    DrawingOriginSection.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            CreateDrawingOriginMenu( LOCTEXT("ariane-editor-drawing-origin.label", "Drawing Origin" ) ),
            FText()
        )
    );

    FToolMenuSection& DrawingOrientationSection = iToolMenu->AddSection("DrawingOrientation");

    DrawingOrientationSection.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            CreateDrawingOrientationMenu( LOCTEXT("ariane-editor-drawing-orientation.label", "Orientation" ) ),
            FText()
        )
    );

    FToolMenuSection& DrawingCoordinateSystemSection = iToolMenu->AddSection("DrawingCoordinateSystem");

    DrawingCoordinateSystemSection.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            CreateDrawingCoordinateSystemMenu( LOCTEXT("ariane-editor.coordinate-system.label", "Coordinate system" ) ),
            FText()
        )
    );

    FToolMenuSection& DrawingDistanceToPlaneSection = iToolMenu->AddSection("DrawingDistanceToPlane");

    DrawingDistanceToPlaneSection.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            CreateDrawingDistanceToPlaneSpinBox( LOCTEXT("ariane-editor.drawing-distance-to-plane.label", "Distance" ) ),
            FText()
        )
    );

    FToolMenuSection& OverriddenDrawingSettingsSection = iToolMenu->AddSection("OverriddenDrawingSettings");

    OverriddenDrawingSettingsSection.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            CreateOverriddenDrawingSettingsIcon(),
            FText()
        )
    );




    UArianeEditorTool* CurrentTool = GetCurrentTool();
    if (CurrentTool)
    {
        CurrentTool->ExtendToolbar(iToolMenu);
    }
}

void
FArianeEditor::ExtendLevelEditorToolbar( UToolMenu* iToolbar )
{
    ToolbarMenuName = iToolbar->GetMenuName();

    iToolbar->AddDynamicSection(
        "ToolParameters",
        FNewToolMenuDelegate::CreateLambda(
            [this](UToolMenu* iToolMenu)
            {
                //ExtendToolbarSaveAssetButton(iToolMenu);
                ExtendToolbarToolParameters(iToolMenu);
            }
        )
    );
}

// Tools ------------------------------

UArianeEditorTool*
FArianeEditor::GetTool( const FString& ToolType )
{
    for( UArianeEditorTool* Tool : Tools )
    {
        if( Tool->GetType() == ToolType )
        {
            return Tool;
        }
    }

    return nullptr;
}

bool
FArianeEditor::IsCurrentTool( const FString& ToolType )
{
    return ( GetCurrentTool() == GetTool( ToolType ) );
}

UArianeEditorTool*
FArianeEditor::GetCurrentTool()
{
    // Note: EToolSide::Left means "the mouse"
    return Cast<UArianeEditorTool>(GetToolManager()->GetActiveTool( EToolSide::Left ));
}

void
FArianeEditor::SetCurrentTool( const FString& ToolType
                             , EToolShutdownType PreviousToolShutdownType
                             , bool TriggerEvent  )
{
    SetCurrentTool( GetTool( ToolType ), PreviousToolShutdownType, TriggerEvent );
}

void
FArianeEditor::SetCurrentTool( UArianeEditorTool* Tool
                             , EToolShutdownType PreviousToolShutdownType
                             , bool TriggerEvent )
{
    if( TriggerEvent )
        OnPreCurrentToolChanged.Broadcast();

    if( Tool )
    {
        // Note: EToolSide::Left means the mouse
        GetToolManager()->SelectActiveToolType( EToolSide::Left, Tool->GetType() );
        GetToolManager()->ActivateTool( EToolSide::Left );
    }
    else
    {
        GetToolManager()->DeactivateTool( EToolSide::Left, PreviousToolShutdownType );
    }

    if( TriggerEvent )
        OnPostCurrentToolChanged.Broadcast();

    UToolMenus::Get()->RefreshMenuWidget(ToolbarMenuName);
}

void
FArianeEditor::MapShortcuts( const TSharedRef<FUICommandList>& CommandList )
{
    const FArianeEditorCommands& Commands = FArianeEditorCommands::Get();

    CommandList->MapAction( Commands.ActivatePathDrawingTool
                          , FExecuteAction::CreateRaw( this, &FArianeEditor::ActivateToolFromShortcut, UArianeEditorPathDrawingTool::GetStaticType() )
                          , FCanExecuteAction::CreateRaw( this, &FArianeEditor::CanActivateToolFromShortcut, UArianeEditorPathDrawingTool::GetStaticType() ) );

    CommandList->MapAction( Commands.ActivatePathEditTool
                          , FExecuteAction::CreateRaw( this, &FArianeEditor::ActivateToolFromShortcut, UArianeEditorPathEditTool::GetStaticType() )
                          , FCanExecuteAction::CreateRaw( this, &FArianeEditor::CanActivateToolFromShortcut, UArianeEditorPathEditTool::GetStaticType() ) );

    CommandList->MapAction( Commands.ActivateEraserTool
                          , FExecuteAction::CreateRaw( this, &FArianeEditor::ActivateToolFromShortcut, UArianeEditorEraserTool::GetStaticType() )
                          , FCanExecuteAction::CreateRaw( this, &FArianeEditor::CanActivateToolFromShortcut, UArianeEditorEraserTool::GetStaticType() ) );

    CommandList->MapAction( Commands.ActivatePaintBucketTool
                          , FExecuteAction::CreateRaw( this, &FArianeEditor::ActivateToolFromShortcut, UArianeEditorPaintBucketTool::GetStaticType() )
                          , FCanExecuteAction::CreateRaw( this, &FArianeEditor::CanActivateToolFromShortcut, UArianeEditorPaintBucketTool::GetStaticType() ) );
}

void
FArianeEditor::ActivateToolFromShortcut( FString ToolType )
{
    // Re-activating the current tool would restart it
    if( IsCurrentTool( ToolType ) )
    {
        return;
    }

    // Same call as the tool selector
    SetCurrentTool( ToolType, EToolShutdownType::Accept, true );
}

bool
FArianeEditor::CanActivateToolFromShortcut( FString ToolType )
{
    // Same conditions as the tool selector: visible and enabled
    return GetTool( ToolType )->IsActivable() && ( IsSequencerPlaying() == false );
}

UInteractiveToolManager*
FArianeEditor::GetToolManager()
{
    return Toolkit->GetEditorMode()->GetToolsContext()->ToolManager.Get();
}

const TArray<UArianeEditorTool*>&
FArianeEditor::GetTools()
{
    return Tools;
}

void
FArianeEditor::AddToolBuilder( UArianeEditorToolBuilder* ToolBuilder )
{
    // We create the tool here and not in UArianeEditorToolBuilder::BuildTool so that
    // the tool collection is ready for the tool selector widget because GetToolManager()->RegisterToolType
    // does not create the tool right away
    UArianeEditorTool* Tool = ToolBuilder->CreateTool( GetToolManager() );

    Tool->Init( this );

    Tools.Add( Tool );

    GetToolManager()->RegisterToolType( ToolBuilder->GetType(), ToolBuilder );
}

void
FArianeEditor::RegisterTools()
{
    AddToolBuilder( NewObject<UArianeEditorPathDrawingToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorPrimitiveDrawingToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorPathEditToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorPathPushToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorEraserToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorPaintBucketToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorLayerTransformToolBuilder>() );
    AddToolBuilder( NewObject<UArianeEditorUVMappingToolBuilder>() );

    SetCurrentTool( Tools[0], EToolShutdownType::Accept, true );
}

void FArianeEditor::UnregisterTools()
{
    TObjectPtr<UInteractiveToolManager> ToolManager = GetToolManager();

    // will deactivate the current tool.
    SetCurrentTool( nullptr, EToolShutdownType::Completed, true );

    for( UArianeEditorTool* Tool : Tools )
    {
        ToolManager->UnregisterToolType( Tool->GetType() );
    }

/*
    if (ToolManager->HasAnyActiveTool(EToolSide::Left))
    {
            ToolManager->DeactivateTool(EToolSide::Left, EToolShutdownType::Completed);
    }
*/


}

// --------------------- Tabs

void
FArianeEditor::RemoveTab( TSharedPtr<FArianeEditorTab> iTab )
{
    Tabs.Remove( iTab );
}

void
FArianeEditor::AddTab( TSharedPtr<FArianeEditorTab> iTab)
{
    Tabs.Add( iTab );
}

void
FArianeEditor::InitTabs()
{
    AddTab( MakeShared<FArianeEditorColorSelectorTab>(this) );
    AddTab( MakeShared<FArianeEditorLayerStackTab>(this) );
    AddTab( MakeShared<FArianeEditorSceneTreeViewTab>(this) );

    for (const TSharedPtr<FArianeEditorTab> tab : Tabs)
    {
        tab->Init();
    }
}

const TArray<TSharedPtr<FArianeEditorTab>>&
FArianeEditor::GetTabs() const
{
    return Tabs;
}

void
FArianeEditor::CloseAllTabs()
{
    for (TSharedPtr<FArianeEditorTab> tab : Tabs)
    {
        if ( tab->IsOpen() )
        {
            tab->Close();
        }
    }
}

void
FArianeEditor::RegisterTabSpawners()
{
    FLevelEditorModule& LevelEditorModule = FModuleManager::GetModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
    TSharedPtr<FTabManager> TabManager = LevelEditorModule.GetLevelEditorTabManager()->AsShared();
    TSharedPtr<FWorkspaceItem> workspaceMenuCategory = TabManager->AddLocalWorkspaceMenuCategory(FText::FromName( Name ));
    TSharedRef<FWorkspaceItem> workspaceMenuCategoryRef = workspaceMenuCategory.ToSharedRef();

    for ( TSharedPtr<FArianeEditorTab> tab : Tabs )
    {
        tab->Register( workspaceMenuCategoryRef );
    }
}

void
FArianeEditor::UnregisterTabSpawners()
{
    for ( TSharedPtr<FArianeEditorTab> tab : Tabs )
    {
        tab->Unregister();
    }
}

// --------------------------

const FName&
FArianeEditor::GetId() const
{
    return Name;
}

bool
FArianeEditor::GetCursor( EMouseCursor::Type& OutCursor )
{
    UArianeEditorTool* CurrentTool = GetCurrentTool();

    if( CurrentTool )
    {
        // Hidden while the radius is dragged, the cursor is put back where the drag started on release
        if( CurrentTool->IsAdjustingRadius() )
        {
            OutCursor = EMouseCursor::None;
            return true;
        }

        return CurrentTool->GetCursor( OutCursor );
    }

    return false;
}

void
FArianeEditor::Tick( float DeltaTime )
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();
    uint64 UniqueKey = (uint64)this;

    if ( Painting3DComponent == nullptr )
    {
        // Display an error message on the viewport
        GEngine->AddOnScreenDebugMessage ( UniqueKey // use the pointer as the ID
                                         , 0.1f // Short duration
                                         , FColor::Red
                                         , LOCTEXT("ariane-editor.no-actor-selected","No Painting3D Actor selected").ToString() );
    }
    else
    {
        UArianeLayer* CurrentLayer = Painting3DComponent->GetLayerStack()->GetCurrentLayer();

        if( CurrentLayer && CurrentLayer->IsLocked( true ) )
        {
            // Display an error message on the viewport
            GEngine->AddOnScreenDebugMessage ( UniqueKey // use the pointer as the ID
                                             , 0.1f // Short duration
                                             , FColor::Red
                                             , LOCTEXT("ariane-editor.layer-locked","The selected layer is locked").ToString() );
        }
    }
}

void
FArianeEditor::Init()
{
    InitTabs();
}

UWorld*
FArianeEditor::GetWorld()
{
    return Toolkit->GetEditorMode()->GetWorld();
}

AArianePainting3DActor*
FArianeEditor::AddPainting3DActor()
{
    const UArianeEditorUserSettings* Settings = GetDefault<UArianeEditorUserSettings>();
    // The last used level viewport, even if its tab is hidden (GetActiveViewport() would be null, or the PIE game viewport).
    // Null when every level viewport is closed: the actor is created at the origin
    FLevelEditorViewportClient* ViewportClient = GCurrentLevelEditingViewportClient;
    FVector Location = FVector::ZeroVector;
    ULevel* CurrentLevel = GetWorld()->GetCurrentLevel();

    if( ViewportClient )
    {
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );

        // Create the actor at some distance away from the camera
        Location = View->ViewLocation + ( View->GetViewDirection() * Settings->GetDistanceToNewActor() );
    }

    GEditor->BeginTransaction(LOCTEXT("ariane-editor-.new-actor","New Painting3D Actor"));

    CurrentLevel->Modify();

    AArianePainting3DActor* Painting3DActor = Cast<AArianePainting3DActor>( GetWorld()->SpawnActor( AArianePainting3DActor::StaticClass()
                                                                                                  , &Location ) );

    GEditor->EndTransaction();

    GetWorld()->MarkPackageDirty();

    return Painting3DActor;
}

void
FArianeEditor::AddPainting3DComponent( const TArray<class AActor *> iActors )
{
    for( AActor* actor : iActors )
    {
        actor->AddComponentByClass( UArianePainting3DComponent::StaticClass(), false, FTransform(), false );
    }
}

FSimpleDelegate&
FArianeEditor::OnRegenerateToolbarAndMenusDelegate()
{
    return OnRegenerateToolbarAndMenus;
}

void
FArianeEditor::OnEditorSelectionChanged( UObject* NewSelection )
{
    USelection* SelectionSet = Cast<USelection>(NewSelection);

    // we are only interested in selected actors
    if ( SelectionSet == GEditor->GetSelectedActors() )
    {
        OnPre3DPaintingComponentSelectionChanged.Broadcast();

        CurrentPainting3DComponent = nullptr;

        if( SelectionSet )
        {
            TArray<UObject*> SelectedObjects;

            SelectionSet->GetSelectedObjects( SelectedObjects );

            if( SelectedObjects.Num() )
            {
                for( UObject* SelectedObject : SelectedObjects )
                {
                    // Filter calls to the world we are interested in, because USelection::SelectionChangedEvent is a static
                    // delegate and could be called by other Editor Tabs.
                    if( SelectedObject->GetWorld() == GetWorld() )
                    {
                        if( SelectedObject->GetClass() == AArianePainting3DActor::StaticClass() )
                        {
                            AArianePainting3DActor* Painting3DActor = Cast<AArianePainting3DActor>(SelectedObject);

                            CurrentPainting3DComponent = Cast<UArianePainting3DComponent>( Painting3DActor->GetComponentByClass( UArianePainting3DComponent::StaticClass() ) );
                        }

                        if( SelectedObject->GetClass() == UArianePainting3DComponent::StaticClass() )
                        {
                            CurrentPainting3DComponent = Cast<UArianePainting3DComponent>( SelectedObject );
                        }
                    }
                }
            }
        }

        OnPost3DPaintingComponentSelectionChanged.Broadcast();
    }
}

void
FArianeEditor::OnLevelActorDeleted( AActor* DeletedActor )
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    // Sent before the engine unregisters and destroys the components, whereas the selection change comes after:
    // deselect now, so that the tools and widgets unbind from a still valid component
    if( Painting3DComponent && ( Painting3DComponent->GetOwner() == DeletedActor ) )
    {
        OnPre3DPaintingComponentSelectionChanged.Broadcast();

        CurrentPainting3DComponent = nullptr;

        OnPost3DPaintingComponentSelectionChanged.Broadcast();
    }
}

void
FArianeEditor::SetCurrentPainting3DComponent( UArianePainting3DComponent* InPainting3DComponent )
{
    OnPre3DPaintingComponentSelectionChanged.Broadcast();

    CurrentPainting3DComponent = InPainting3DComponent;

    OnPost3DPaintingComponentSelectionChanged.Broadcast();
}

UArianePainting3DComponent*
FArianeEditor::GetCurrentPainting3DComponent()
{
    return CurrentPainting3DComponent.Get();
}

FArianeEditor::FOnCurrentToolChanged&
FArianeEditor::OnPreCurrentToolChangedDelegate()
{
    return OnPreCurrentToolChanged;
}

FArianeEditor::FOnCurrentToolChanged&
FArianeEditor::OnPostCurrentToolChangedDelegate()
{
    return OnPostCurrentToolChanged;
}

FArianeEditor::FOn3DPaintingComponentSelectionChanged&
FArianeEditor::OnPre3DPaintingComponentSelectionChangedDelegate()
{
    return OnPre3DPaintingComponentSelectionChanged;
}

FArianeEditor::FOn3DPaintingComponentSelectionChanged&
FArianeEditor::OnPost3DPaintingComponentSelectionChangedDelegate()
{
    return OnPost3DPaintingComponentSelectionChanged;
}

::ULIS::FColor
FArianeEditor::GetPaintColor()
{
    return PaintColor;
}

void
FArianeEditor::SetPaintColor( const ::ULIS::FColor& InPaintColor )
{
    PaintColor = InPaintColor;
}

EOdysseyPainterEditorColorType
FArianeEditor::GetColorType()
{
    return ColorType;
}

void
FArianeEditor::SetColorType( EOdysseyPainterEditorColorType& InColorType )
{
    ColorType = InColorType;
}

void
FArianeEditor::AddReferencedObjects( FReferenceCollector& Collector )
{

}

FString
FArianeEditor::GetReferencerName() const
{
    return "FArianeEditor";
}

void
FArianeEditor::UngroupSelectedGroups()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            FArianeGroup* RootGroup = VectorLayer->GetDrawing()->GetRootGroup();
            UArianeDrawing* Drawing = VectorLayer->GetDrawing();
            // work on a copy because we may alter the  selection
            TArray<FArianeObject*> SelectedObjects = Drawing->GetSelectedObjects();

            // for undos in case a transaction is opened by the caller
            Drawing->Modify();

            for( FArianeObject* SelectedObject : SelectedObjects )
            {
                if( SelectedObject != RootGroup )
                {
                    if( SelectedObject->GetClass() == FArianeGroup::StaticClass() )
                    {
                        FArianeGroup* SelectedGroup = static_cast<FArianeGroup*>(SelectedObject);
                        // we work on a copy of the array because the hierarchy will be modified
                        TArray<FArianeObject*> Children = SelectedGroup->GetChildren();

                        // Children take the group's place, keeping their order
                        FArianeObject* InsertAfter = SelectedGroup;

                        for( FArianeObject* Child : Children )
                        {
                            SelectedGroup->GetParent()->TransferChild( Child, InsertAfter );
                            InsertAfter = Child;
                        }

                        // The group is empty now: remove it and free it (RemoveChild also unselects it)
                        SelectedGroup->GetParent()->RemoveChild( SelectedGroup, true );
                    }
                }
            }

            Painting3DComponent->Update( false );
        }
    }
}

void
FArianeEditor::GroupSelectedObjects( const FName& NewGroupName )
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            // for undos in case a transaction is opened by the caller
            VectorLayer->GetDrawing()->Modify();

            FArianeGroup* RootGroup = VectorLayer->GetDrawing()->GetRootGroup();
            FArianeObject* FosterParent = RootGroup;
            TArray<FArianeObject*> ObjectsToRegroup;

            if( RootGroup->IsSelected() == false )
            {
                VectorLayer->GetDrawing()->GetSelectedTrees( ObjectsToRegroup );

                if( ObjectsToRegroup.Num() >= 2 )
                {
                    FArianeGroup* NewGroup = VectorLayer->GetDrawing()->AllocGroup( NewGroupName, EArianeAllocationModel::InstancedStruct );

                    FosterParent = ObjectsToRegroup[0]->GetParent();

                    // Check if they all belong to the same parent
                    for( int32 i = 1; i < ObjectsToRegroup.Num(); i++ )
                    {
                        FArianeObject* SelectedObject = ObjectsToRegroup[i];

                        if( SelectedObject->GetParent() != FosterParent )
                        {
                            // if they don't belong to the same parent, use the RootGroup as the new group's parent
                            FosterParent = RootGroup;

                            break;
                        }
                    }

                    // Final step
                    FosterParent->AppendChild( NewGroup, FArianeObject::ETransformPolicy::KeepRelative );

                    // Keep the objects' order inside the new group
                    FArianeObject* InsertAfter = nullptr;

                    for( FArianeObject* ObjectToRegroup : ObjectsToRegroup )
                    {
                        NewGroup->TransferChild( ObjectToRegroup, InsertAfter );
                        InsertAfter = ObjectToRegroup;
                    }

                    Painting3DComponent->Update( false );
                }
            }
        }
    }
}

void
FArianeEditor::SelectAllObjects()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            FArianeGroup* RootGroup = VectorLayer->GetDrawing()->GetRootGroup();

            // for undos in case a transaction is opened by the caller. Modify( false ): a selection does not dirty the level
            VectorLayer->GetDrawing()->Modify( false );

            FArianeObject::Traverse( RootGroup
                                   , FArianeObject::ETraversalPolicy::AllChildren
                                   , [ VectorLayer ] ( FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
                {
                    if( Object->IsSelected() == false )
                    {
                        VectorLayer->GetDrawing()->SelectObject( Object );
                    }

                    return FArianeObject::ETraversalReturnValue::Continue;
                } );

            // Will trigger an Update event, signaling the listenning widgets that something has changed.
            // here the selection flag has changed.
            Painting3DComponent->Update( false );
        }
    }
}

void
FArianeEditor::DeleteSelectedObjects()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            FArianeGroup* RootGroup = VectorLayer->GetDrawing()->GetRootGroup();
            TArray<FArianeObject*> ObjectsToDelete;

            // for undos in case a transaction is opened by the caller
            VectorLayer->GetDrawing()->Modify();

            if( RootGroup->IsSelected() == false )
            {
                VectorLayer->GetDrawing()->GetSelectedTrees( ObjectsToDelete );

                // We need to clear the selection because ObjectsToDelete may not contain all selected objects
                VectorLayer->GetDrawing()->ClearObjectSelection();

                for( FArianeObject* ObjectToDelete : ObjectsToDelete )
                {
                    ObjectToDelete->GetParent()->RemoveChild( ObjectToDelete, true );
                }

                Painting3DComponent->Update( false );
            }
        }
    }
}

void
FArianeEditor::MoveSelectionToNewLayer()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerStack* LayerStack = Painting3DComponent->GetLayerStack();
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

        if( VectorLayer )
        {
            TArray<FArianeObject*> SelectedTrees;

            LayerStack->Modify();

            UArianeLayerVector* NewLayer = LayerStack->CreateVectorLayer( VectorLayer->GetParentFolder(), true );

            // for undos in case a transaction is opened by the caller
            VectorLayer->GetDrawing()->Modify();
            VectorLayer->GetDrawing()->GetSelectedTrees( SelectedTrees );

            for( FArianeObject* SelectedTree : SelectedTrees )
            {
                if( SelectedTree->GetParent() )
                {
                    FArianeObject::FCopyArgs CopyArgs = { .Flags = {}
                                                        , .AllocationModel = EArianeAllocationModel::InstancedStruct
                                                        , .Drawing = NewLayer->GetDrawing() };

                    FArianeObject* SelectedTreeCopy = SelectedTree->Copy( CopyArgs );

                    NewLayer->GetDrawing()->GetRootGroup()->AppendChild( SelectedTreeCopy, FArianeObject::ETransformPolicy::KeepAbsolute );

                    SelectedTree->GetParent()->RemoveChild( SelectedTree, true );

                    SelectedTreeCopy->UpdateTransform();
                }
            }

            Painting3DComponent->Update( false );
        }
    }
}

void
FArianeEditor::ConvertPrimitives( UArianePainting3DComponent* Painting3DComponent
                                , TArray<FArianePrimitive*>& PrimitivesToConvert )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

    // for undos in case a transaction is opened by the caller
    VectorLayer->GetDrawing()->Modify();

    for( FArianePrimitive* PrimitiveToConvert : PrimitivesToConvert )
    {
        UArianeDrawing *Drawing = PrimitiveToConvert->GetDrawing();
        TArray<FArianeObject*> Children;
        FArianePath* Path;

        Children = PrimitiveToConvert->GetChildren();

        // first step: remove the children first or else the conversion will convert all children primitives
        // even the one that were not selected
        for( FArianeObject* Child : Children )
        {
            PrimitiveToConvert->RemoveChild( Child, false ); // remove but do not free the child
        }

        // second step: convert
        Path = PrimitiveToConvert->Convert( FArianePrimitive::EConversionFlags::Bezier );

        // third step: append children
        for( FArianeObject* Child : Children )
        {
            Path->AppendChild( Child, FArianeObject::ETransformPolicy::KeepRelative );
        }

        // final step: append the converted path and remove the primitive
        PrimitiveToConvert->GetParent()->AppendChild( Path, FArianeObject::ETransformPolicy::KeepRelative );

        Path->UpdateTransform();

        PrimitiveToConvert->GetParent()->RemoveChild( PrimitiveToConvert, true );
    }

    Painting3DComponent->Update( false );
}

void
FArianeEditor::ConvertSelectedPrimitives()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            TArray<FArianePrimitive*> PrimitivesToConvert;

            // for undos in case a transaction is opened by the caller
            VectorLayer->GetDrawing()->Modify();

            PrimitivesToConvert.Reserve( VectorLayer->GetDrawing()->GetSelectedObjects().Num() );

            for( FArianeObject* SelectedObject : VectorLayer->GetDrawing()->GetSelectedObjects() )
            {
                if( SelectedObject->HasBaseClass( FArianePrimitive::StaticClass() ) )
                {
                    FArianePrimitive* SelectedPrimitive = static_cast<FArianePrimitive*>(SelectedObject);

                    PrimitivesToConvert.Add( SelectedPrimitive );
                }
            }

            ConvertPrimitives( Painting3DComponent, PrimitivesToConvert );
        }
    }
}

void
FArianeEditor::CopySelectedObjects()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();
    FArianeClipboard& Clipboard = GetClipboard();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            TArray<FArianeObject*> ObjectsToCopy;

            VectorLayer->GetDrawing()->GetSelectedTrees( ObjectsToCopy );

            if( ObjectsToCopy.Num() )
            {
                FArianeObject::FCopyArgs CopyArgs;

                CopyArgs.Drawing = VectorLayer->GetDrawing();
                CopyArgs.AllocationModel = EArianeAllocationModel::OperatingSystem;

                // free copied objects
                for( FArianeObject* ObjectToCopy : Clipboard.CopiedObjects )
                {
                    delete ObjectToCopy;
                }

                Clipboard.CopiedObjects.Empty();

                for( FArianeObject* ObjectToCopy : ObjectsToCopy )
                {
                    // We alloc with new because we don't want this object to be saved by the serialization
                    // that saves all objects allocated as instanced structs. We want independent objects to store in
                    // a clipboard
                    Clipboard.CopiedObjects.Add ( ObjectToCopy->Copy( CopyArgs ) );
                }
            }
        }
    }
}

void
FArianeEditor::PasteObjects()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();
    FArianeClipboard& Clipboard = GetClipboard();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            if( Clipboard.CopiedObjects.Num() )
            {
                TArray<FArianeObject*> SelectedTrees;
                FArianeObject* Destination = VectorLayer->GetDrawing()->GetRootGroup();
                FArianeObject::FCopyArgs CopyArgs = FArianeObject::FCopyArgs();

                // ECopyFlags::AllocByLayer means the allocation will be made as FInstancedstruct, thus saved by
                // Unreal Engine's serialization
                CopyArgs.Flags = FArianeObject::ECopyFlags::Rename;
                CopyArgs.AllocationModel = EArianeAllocationModel::InstancedStruct;
                CopyArgs.Drawing = VectorLayer->GetDrawing();

                VectorLayer->GetDrawing()->GetSelectedTrees( SelectedTrees );

                Destination = ( SelectedTrees.Num() == 1 ) ? SelectedTrees[0]
                                                           : VectorLayer->GetDrawing()->GetRootGroup();

                // for undos in case a transaction is opened by the caller
                VectorLayer->GetDrawing()->Modify();

                VectorLayer->GetDrawing()->ClearObjectSelection();

                for( FArianeObject* CopiedObject : Clipboard.CopiedObjects )
                {
                    // Copy allocates the whole tree in CopyArgs.Drawing, the destination drawing: nothing to reset
                    FArianeObject* PasteObject = CopiedObject->Copy( CopyArgs );

                    Destination->AppendChild( PasteObject, FArianeObject::ETransformPolicy::KeepAbsolute );

                    VectorLayer->GetDrawing()->SelectObject( PasteObject );
                }

                Painting3DComponent->Update( false );
            }
        }
    }
}

// DuplicateObject only deep-copies subobjects: a folder's children (outer = layer stack) would be shared
// with the source, so the tree is duplicated level by level
UArianeLayer*
FArianeEditor::DuplicateLayerTree( UArianeLayer* SourceLayer, UObject* Outer )
{
    FObjectDuplicationParameters Parameters = InitStaticDuplicateObjectParams( SourceLayer, Outer );

    // The copy is only storage, like a serialization: it's loaded when pasted (PasteLayerTree duplicates it
    // again). Its drawing's PostLoad would run while the duplicated AttachParent is still the source's
    // folder, and register the copy there
    Parameters.bSkipPostLoad = true;

    UArianeLayer* LayerCopy = CastChecked<UArianeLayer>( StaticDuplicateObjectEx( Parameters ) );
    UArianeLayerFolder* SourceFolder = Cast<UArianeLayerFolder>(SourceLayer);

    // The duplicated AttachParent still points to the source's folder: it would keep the level alive
    // (fatal "World Memory Leaks" on map change). The pasted copy is attached by AddLayer
    LayerCopy->SetupAttachment( nullptr );

    if( SourceFolder )
    {
        UArianeLayerFolder* FolderCopy = Cast<UArianeLayerFolder>(LayerCopy);

        // The duplicated array still points to the source's children
        FolderCopy->GetChildLayers().Empty();

        for( UArianeLayer* SourceChild : SourceFolder->GetChildLayers() )
        {
            FolderCopy->GetChildLayers().Add( DuplicateLayerTree( SourceChild, Outer ) );
        }
    }

    return LayerCopy;
}

// Each level of the clipboard tree is duplicated, then attached and registered in the stack by AddLayer
UArianeLayer*
FArianeEditor::PasteLayerTree( UArianeLayerStack* LayerStack, UArianeLayerFolder* FosterFolder, UArianeLayer* ClipboardLayer )
{
    // Same outer as the layers created by the layer stack.
    // Note: was Painting3DComponent->GetOwner(), with the comment "The outer must be the AActor or else
    // the TEDS system could crash". Restore it if TEDS crashes again
    UArianeLayer* LayerCopy = DuplicateObject<UArianeLayer>( ClipboardLayer, LayerStack );
    UArianeLayerFolder* FolderCopy = Cast<UArianeLayerFolder>(LayerCopy);

    LayerCopy->RegisterComponent();

    // The copy has no attach parent: its world transform is meaningless, it keeps its offset relative to its folder
    LayerStack->AddLayer( FosterFolder, LayerCopy, false, FAttachmentTransformRules::KeepRelativeTransform );

    if( FolderCopy )
    {
        // The duplicated array still points to the clipboard's children: they are pasted one by one instead
        FolderCopy->GetChildLayers().Empty();

        for( UArianeLayer* ClipboardChild : Cast<UArianeLayerFolder>(ClipboardLayer)->GetChildLayers() )
        {
            PasteLayerTree( LayerStack, FolderCopy, ClipboardChild );
        }
    }

    return LayerCopy;
}

void
FArianeEditor::CopySelectedLayers()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();
    FArianeClipboard& Clipboard = GetClipboard();

    if( Painting3DComponent )
    {
        UArianeLayerStack* LayerStack = Painting3DComponent->GetLayerStack();
        TArray<UArianeLayer*> SelectedTrees;

        LayerStack->GetSelectedTrees( SelectedTrees );

        Clipboard.CopiedLayers.Empty();

        for( UArianeLayer* Layer : SelectedTrees )
        {
            FArianeCopiedLayer CopiedLayer;

            CopiedLayer.Layer = DuplicateLayerTree( Layer, GetTransientPackage() );
            CopiedLayer.WorldTransform = Layer->GetComponentTransform();

            Clipboard.CopiedLayers.Add( CopiedLayer );
        }

        //Painting3DComponent.Get()->CopySelectedLayers();
    }

    GEditor->NoteSelectionChange();
}

void
FArianeEditor::PasteLayers()
{
    UArianePainting3DComponent* Painting3DComponent = GetCurrentPainting3DComponent();
    FArianeClipboard& Clipboard = GetClipboard();

    if( Painting3DComponent )
    {
        UArianeLayerStack* LayerStack = Painting3DComponent->GetLayerStack();
        TArray<UArianeLayer*> SelectedTrees;
        UArianeLayerFolder* ReceiverFolder = LayerStack->GetRootFolder();

        LayerStack->GetSelectedTrees( SelectedTrees );

        if( SelectedTrees.Num() == 1 )
        {
            UArianeLayer* SelectedLayer = SelectedTrees[0];
            UArianeLayerFolder* SelectedFolder = Cast<UArianeLayerFolder>(SelectedLayer);

            if( SelectedFolder )
            {
                ReceiverFolder = SelectedFolder;
            }
        }

        // A single hierarchy event for the whole paste (AddLayer is called with bTriggerEvent = false)
        LayerStack->OnPreHierarchyChangedDelegate().Broadcast();

        LayerStack->Modify();
        ReceiverFolder->Modify();

        for( const FArianeCopiedLayer& CopiedLayer : Clipboard.CopiedLayers )
        {
            UArianeLayer* PastedLayer = PasteLayerTree( LayerStack, ReceiverFolder, CopiedLayer.Layer );

            // Same world placement as the source (its children follow, attached relative to it)
            PastedLayer->SetWorldTransform( CopiedLayer.WorldTransform );
        }

        LayerStack->OnPostHierarchyChangedDelegate().Broadcast();

        Painting3DComponent->Update( false );
    }

    GEditor->NoteSelectionChange();
}

#undef LOCTEXT_NAMESPACE
