// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardScene.h"

#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"

#include "InteractiveStoryboardErrors.h"
#include "InteractiveStoryboardModule.h"

using Odyssey::InteractiveStoryboard::ReportError;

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

//static
FVector2D
UInteractiveStoryboardScene::GetDefaultSceneSize()
{
    return FVector2D( 1920.0, 1080.0 );
}

bool
UInteractiveStoryboardScene::ExitScene( FName OutputValue )
{
    if( !IsOutputValue( OutputValue ) )
    {
        ReportError( FString::Printf( TEXT( "Scene '%s' cannot exit with '%s': this value is not one of its output values" ), *GetName(), *OutputValue.ToString() ), { GetClass() } );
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

const FSlateBrush&
UInteractiveStoryboardScene::GetBackgroundBrush() const
{
    return BackgroundBrush;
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
UInteractiveStoryboardScene::ReleaseSlateResources( bool bReleaseChildren ) //override
{
    Super::ReleaseSlateResources( bReleaseChildren );

    SceneBorder.Reset();
    SceneBox.Reset();
    BackgroundImage.Reset();
}

TSharedRef<SWidget>
UInteractiveStoryboardScene::RebuildWidget() //override
{
    // Content of the blueprint (its root widget, a canvas panel by default)
    TSharedRef<SWidget> Content = Super::RebuildWidget();

    UpdateBackgroundTexture();

    return SAssignNew( SceneBorder, SBorder )
        .BorderImage( &BorderBrush )
        .BorderBackgroundColor( BackgroundColor )
        .Padding( 0.f )
        .HAlign( HAlign_Fill )
        .VAlign( VAlign_Fill )
        [
            SNew( SScaleBox )
            .Stretch( EStretch::ScaleToFit )
            .HAlign( HAlign_Center )
            .VAlign( VAlign_Center )
            [
                // Size of the background, whatever the desired size of the content: the scale box scales the scene, not its content
                SAssignNew( SceneBox, SBox )
                .WidthOverride( BackgroundBrush.ImageSize.X )
                .HeightOverride( BackgroundBrush.ImageSize.Y )
                [
                    SNew( SOverlay )
                    + SOverlay::Slot()
                    .Padding( 0.f )
                    .HAlign( HAlign_Fill )
                    .VAlign( VAlign_Fill )
                    [
                        SAssignNew( BackgroundImage, SImage )
                        .Image( &BackgroundBrush )
                    ]
                    + SOverlay::Slot()
                    .Padding( 0.f )
                    .HAlign( HAlign_Fill )
                    .VAlign( VAlign_Fill )
                    [
                        Content
                    ]
                ]
            ]
        ];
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
    // The brush takes the size of the texture, so the scene (and its content) takes the size of the background
    BackgroundBrush.SetResourceObject( BackgroundTexture );
    if( BackgroundTexture )
    {
#if WITH_EDITOR
        // The size is only known once the texture is compiled
        FTextureCompilingManager::Get().FinishCompilation( { BackgroundTexture.Get() } );
#endif
        // Like UImage, the texture is used as UI: keep it fully loaded
        BackgroundTexture->bForceMiplevelsToBeResident = true;
        BackgroundTexture->bIgnoreStreamingMipBias = true;

        BackgroundBrush.DrawAs = ESlateBrushDrawType::Image;
        BackgroundBrush.ImageSize = FVector2D( BackgroundTexture->GetSizeX(), BackgroundTexture->GetSizeY() );
    }
    else
    {
        BackgroundBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
        BackgroundBrush.ImageSize = GetDefaultSceneSize();
    }

    if( SceneBox )
    {
        SceneBox->SetWidthOverride( BackgroundBrush.ImageSize.X );
        SceneBox->SetHeightOverride( BackgroundBrush.ImageSize.Y );
    }

    if( BackgroundImage )
    {
        // The brush is referenced by the image: only its content changes
        BackgroundImage->Invalidate( EInvalidateWidgetReason::Layout );
    }
}

void
UInteractiveStoryboardScene::UpdateBackgroundColor()
{
    if( !SceneBorder )
        return;

    SceneBorder->SetBorderBackgroundColor( BackgroundColor );
}
