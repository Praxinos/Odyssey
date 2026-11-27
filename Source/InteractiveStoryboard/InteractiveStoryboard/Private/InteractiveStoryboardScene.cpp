// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardScene.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

#include "InteractiveStoryboardModule.h"

UInteractiveStoryboardScene::UInteractiveStoryboardScene( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
}

//static
Odyssey::InteractiveStoryboard::FOnAnySceneExited&
UInteractiveStoryboardScene::OnAnySceneExited()
{
    static Odyssey::InteractiveStoryboard::FOnAnySceneExited Event;
    return Event;
}

bool
UInteractiveStoryboardScene::ExitScene( FName OutputValue )
{
    if( !IsOutputValue( OutputValue ) )
    {
        UE_LOG( LogInteractiveStoryboard, Warning, TEXT( "Scene '%s' cannot exit with '%s': this value is not one of its output values" ), *GetName(), *OutputValue.ToString() );
        return false;
    }

    OnSceneExited.Broadcast( this, OutputValue );
    OnAnySceneExited().Broadcast( this, OutputValue );

    return true;
}

bool
UInteractiveStoryboardScene::IsOutputValue( FName OutputValue ) const
{
    return !OutputValue.IsNone() && OutputValues.Contains( OutputValue );
}

const TArray<FName>&
UInteractiveStoryboardScene::GetOutputValues() const
{
    return OutputValues;
}

UTexture2D*
UInteractiveStoryboardScene::GetBackgroundTexture() const
{
    return BackgroundTexture;
}

void
UInteractiveStoryboardScene::SetBackgroundTexture( UTexture2D* Texture )
{
    BackgroundTexture = Texture;
    UpdateBackgroundTexture();
}

FLinearColor
UInteractiveStoryboardScene::GetBackgroundColor() const
{
    return BackgroundColor;
}

void
UInteractiveStoryboardScene::SetBackgroundColor( FLinearColor Color )
{
    BackgroundColor = Color;
    UpdateBackgroundColor();
}

void
UInteractiveStoryboardScene::SynchronizeProperties() //override
{
    Super::SynchronizeProperties();

    UpdateBackgroundTexture();
    UpdateBackgroundColor();
}

#if WITH_EDITOR
void
UInteractiveStoryboardScene::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) //override
{
    Super::PostEditChangeProperty( PropertyChangedEvent );

    const FName PropertyName = PropertyChangedEvent.GetMemberPropertyName();
    if( PropertyName == GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardScene, BackgroundTexture ) )
    {
        UpdateBackgroundTexture();
    }
    else if( PropertyName == GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardScene, BackgroundColor ) )
    {
        UpdateBackgroundColor();
    }
}
#endif

void
UInteractiveStoryboardScene::UpdateBackgroundTexture()
{
    if( !BackgroundImage )
        return;

    // Match the texture size, so the scene (and its canvas) takes the size of the background
    BackgroundImage->SetBrushFromTexture( BackgroundTexture, /* bMatchSize */ true );
}

void
UInteractiveStoryboardScene::UpdateBackgroundColor()
{
    if( !SceneBorder )
        return;

    SceneBorder->SetBrushColor( BackgroundColor );
}
