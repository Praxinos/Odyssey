// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "ArianeEditorUserSettings.h"
// Unreal headers
#include "Materials/Material.h"
// Ariane headers
#include "ArianePainting3DComponent.h"

#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "EngineUtils.h"

namespace GridDefaults
{
    // Shared by the constructor and ResetGridToDefaults() so both stay in sync
    const double Size = 1000.0;
    const double Opacity = 0.20;
    const FLinearColor LineColor( 0.5f, 0.5f, 0.5f );       // FLinearColor::Gray
    const FLinearColor BackgroundColor( 1.0f, 1.0f, 1.0f ); // FLinearColor::White
    const bool bWithBackground = false;
}

UArianeEditorUserSettings::UArianeEditorUserSettings( const FObjectInitializer& iObjectInitializer )
    : Super( iObjectInitializer )
    , DistanceToNewActor( 200 )
    , DefaultPathDrawingMaterial( Cast<UMaterial>( StaticLoadObject( UMaterial::StaticClass()
                                                                   , nullptr
                                                                   , TEXT("/Odyssey/Materials/ArianeDefaultMaterial.ArianeDefaultMaterial") ) ) )
    , GridSize( GridDefaults::Size )
    , GridOpacity( GridDefaults::Opacity )
    , GridLineColor( GridDefaults::LineColor )
    , GridBackgroundColor( GridDefaults::BackgroundColor )
    , bGridWithBackground( GridDefaults::bWithBackground )
    , GridXAxisColor( FLinearColor::Red )
    , GridYAxisColor( FLinearColor::Green )
    , HUDForegroundColor ( FColor( 0, 169, 157, 255 ) ) // Odyssey's teal

{
}

//Static
UArianeEditorUserSettings*
UArianeEditorUserSettings::Get()
{
    return CastChecked<UArianeEditorUserSettings>(UArianeEditorUserSettings::StaticClass()->GetDefaultObject());
}

#if WITH_EDITOR
void
UArianeEditorUserSettings::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent )
{
    if( PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED( UArianeEditorUserSettings, GridSize ) )
    {
        //OnGridSizeChanged.Broadcast();
    }

    PushRuntimeSettings();

    Super::PostEditChangeProperty( PropertyChangedEvent );
}
#endif

double
UArianeEditorUserSettings::GetGridSize() const
{
    return GridSize;
}

void
UArianeEditorUserSettings::SetGridSize( double InGridSize )
{
    if( GridSize == InGridSize )
        return;

    GridSize = InGridSize;

/** Gary
    if( !bIsInteractiveMode )
        SaveConfig();
*/

    //OnGridSizeChanged.Broadcast();
}

/*
UArianeEditorUserSettings::FOnGridSizeChanged&
UArianeEditorUserSettings::GetOnGridSizeChanged()
{
    return OnGridSizeChanged;
}
*/


double
UArianeEditorUserSettings::GetGridOpacity() const
{
    return GridOpacity;
}

void
UArianeEditorUserSettings::SetGridOpacity( double InGridOpacity )
{
    GridOpacity = InGridOpacity;
}

FLinearColor
UArianeEditorUserSettings::GetGridLineColor() const
{
    return GridLineColor;
}

void
UArianeEditorUserSettings::SetGridLineColor( FLinearColor InGridLineColor )
{
    GridLineColor = InGridLineColor;
}

FLinearColor
UArianeEditorUserSettings::GetGridBackgroundColor() const
{
    return GridBackgroundColor;
}

void
UArianeEditorUserSettings::SetGridBackgroundColor( FLinearColor InGridBackgroundColor )
{
    GridBackgroundColor = InGridBackgroundColor;
}

bool
UArianeEditorUserSettings::GetGridWithBackground() const
{
    return bGridWithBackground;
}

void
UArianeEditorUserSettings::SetGridWithBackground( bool InGridWithBackground )
{
    bGridWithBackground = InGridWithBackground;
}

FLinearColor
UArianeEditorUserSettings::GetGridXAxisColor() const
{
    return GridXAxisColor;
}

void
UArianeEditorUserSettings::SetGridXAxisColor( FLinearColor InGridXAxisColor )
{
    GridXAxisColor = InGridXAxisColor;
}

FLinearColor
UArianeEditorUserSettings::GetGridYAxisColor() const
{
    return GridYAxisColor;
}

void
UArianeEditorUserSettings::SetGridYAxisColor( FLinearColor InGridYAxisColor )
{
    GridYAxisColor = InGridYAxisColor;
}

void
UArianeEditorUserSettings::ResetGridToDefaults()
{
    GridSize = GridDefaults::Size;
    GridOpacity = GridDefaults::Opacity;
    GridLineColor = GridDefaults::LineColor;
    GridBackgroundColor = GridDefaults::BackgroundColor;
    bGridWithBackground = GridDefaults::bWithBackground;
}

double
UArianeEditorUserSettings::GetDistanceToNewActor() const
{
    return DistanceToNewActor;
}

void
UArianeEditorUserSettings::SetDistanceToNewActor( double InDistanceToNewActor )
{
    DistanceToNewActor = InDistanceToNewActor;
}


FColor
UArianeEditorUserSettings::GetHUDForegroundColor() const
{
    return HUDForegroundColor;
}

void
UArianeEditorUserSettings::PushRuntimeSettings() const
{
    UArianePainting3DComponent::SetHUDForegroundColor( HUDForegroundColor );
}

void
UArianeEditorUserSettings::SetDefaultPathDrawingMaterial( UMaterial* InDefaultPathDrawingMaterial )
{
    DefaultPathDrawingMaterial = InDefaultPathDrawingMaterial;
}

UMaterial*
UArianeEditorUserSettings::GetDefaultPathDrawingMaterial() const
{
    return DefaultPathDrawingMaterial;
}
