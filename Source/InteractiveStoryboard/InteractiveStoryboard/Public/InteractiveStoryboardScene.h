// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"

#include "InteractiveStoryboardScene.generated.h"

class UBorder;
class UCanvasPanel;
class UImage;
class UInteractiveStoryboardScene;
class UOverlay;
class UScaleBox;
class UTexture2D;

/**
 * Signature of the event broadcast when a scene exits.
 *
 * @param Scene        The scene which exits.
 * @param OutputValue  The output value the scene exits with.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams( FInteractiveStoryboardSceneExitedSignature, UInteractiveStoryboardScene*, Scene, FName, OutputValue );

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Native event broadcast when any scene exits.
 *
 * Meant to be listened by systems (like a future storyboard subsystem)
 * which need to follow every scene without binding each instance.
 */
DECLARE_MULTICAST_DELEGATE_TwoParams( FOnAnySceneExited, UInteractiveStoryboardScene* /* Scene */, FName /* OutputValue */ );

/**
 * Names of the widgets bound by UInteractiveStoryboardScene.
 *
 * They must match the names of its BindWidget properties.
 */
namespace SceneWidgetNames
{
inline constexpr const TCHAR* Border = TEXT( "SceneBorder" );
inline constexpr const TCHAR* ScaleBox = TEXT( "SceneScaleBox" );
inline constexpr const TCHAR* Overlay = TEXT( "SceneOverlay" );
inline constexpr const TCHAR* Image = TEXT( "BackgroundImage" );
inline constexpr const TCHAR* Canvas = TEXT( "SceneCanvas" );
} // namespace SceneWidgetNames

} // namespace InteractiveStoryboard
} // namespace Odyssey

/**
 * A scene of an interactive storyboard.
 *
 * Base class of the Widget Blueprints used as scenes. The widget tree
 * of such a blueprint is created by the editor module as:
 *
 *   SceneBorder (Border)
 *   - SceneScaleBox (Scale Box)
 *     - SceneOverlay (Overlay)
 *       - BackgroundImage (Image)
 *       - SceneCanvas (Canvas Panel)
 *
 * The overlay takes the size of the background texture, and the scale
 * box fits it into the available space. Widgets added in SceneCanvas
 * are thus positioned and sized in background texture pixels,
 * whatever the screen resolution.
 *
 * A scene ends by calling ExitScene() with one of its OutputValues.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( Abstract, meta = ( DisplayName = "Interactive Storyboard Scene" ) )
class INTERACTIVESTORYBOARD_API UInteractiveStoryboardScene
    : public UUserWidget
{
    GENERATED_BODY()

public:
    UInteractiveStoryboardScene( const FObjectInitializer& ObjectInitializer );

public:
    /**
     * Return the native event broadcast when any scene exits.
     *
     * The event is broadcast after OnSceneExited of the exiting scene.
     */
    static Odyssey::InteractiveStoryboard::FOnAnySceneExited& OnAnySceneExited();

public:
    /**
     * Exit the scene with an output value.
     *
     * Broadcast OnSceneExited, then the native OnAnySceneExited event.
     * Nothing is broadcast if the value is not in OutputValues.
     * Return true if the scene exited.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Scene" )
    bool ExitScene( UPARAM( meta = ( GetOptions = "GetOutputValues" ) ) FName OutputValue );

    /**
     * Check if a value is one of the output values of the scene.
     *
     * Return true if the value is in OutputValues.
     */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Scene" )
    bool IsOutputValue( FName OutputValue ) const;

    /** Return all the possible output values of the scene. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Scene" )
    const TArray<FName>& GetOutputValues() const;

    /** Return the texture displayed in the background. */
    UFUNCTION( BlueprintGetter )
    UTexture2D* GetBackgroundTexture() const;

    /**
     * Set the texture displayed in the background.
     *
     * The scene takes the size of this texture.
     */
    UFUNCTION( BlueprintSetter )
    void SetBackgroundTexture( UTexture2D* Texture );

    /** Return the color around the scene. */
    UFUNCTION( BlueprintGetter )
    FLinearColor GetBackgroundColor() const;

    /** Set the color around the scene. */
    UFUNCTION( BlueprintSetter )
    void SetBackgroundColor( FLinearColor Color );

protected:
    //~ Begin UWidget
    virtual void SynchronizeProperties() override;
    //~ End UWidget

#if WITH_EDITOR
    //~ Begin UObject
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) override;
    //~ End UObject
#endif

private:
    /** Apply BackgroundTexture to BackgroundImage. */
    void UpdateBackgroundTexture();

    /** Apply BackgroundColor to SceneBorder. */
    void UpdateBackgroundColor();

public:
    /**
     * Event called when the scene exits.
     *
     * Receive the scene and the output value it exits with.
     */
    UPROPERTY( BlueprintAssignable, Category = "Interactive Storyboard|Scene" )
    FInteractiveStoryboardSceneExitedSignature OnSceneExited;

protected:
    /**
     * All the possible output values of the scene.
     *
     * Each value is a way to leave the scene, like a choice of the
     * player, and is given to ExitScene().
     */
    UPROPERTY( EditDefaultsOnly, BlueprintReadOnly, Category = "Interactive Storyboard|Scene" )
    TArray<FName> OutputValues;

    /** Border filling the widget, colored with BackgroundColor. */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Scene", meta = ( BindWidget ) )
    TObjectPtr<UBorder> SceneBorder;

    /** Scale box fitting the scene into the available space. */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Scene", meta = ( BindWidget ) )
    TObjectPtr<UScaleBox> SceneScaleBox;

    /** Overlay stacking the background image and the canvas. */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Scene", meta = ( BindWidget ) )
    TObjectPtr<UOverlay> SceneOverlay;

    /** Image displaying BackgroundTexture. */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Scene", meta = ( BindWidget ) )
    TObjectPtr<UImage> BackgroundImage;

    /**
     * Canvas receiving the widgets of the scene.
     *
     * Its coordinates are in background texture pixels.
     */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Scene", meta = ( BindWidget ) )
    TObjectPtr<UCanvasPanel> SceneCanvas;

private:
    /**
     * Texture displayed in the background of the scene.
     *
     * The scene takes the size of this texture.
     */
    UPROPERTY( EditAnywhere, BlueprintGetter = GetBackgroundTexture, BlueprintSetter = SetBackgroundTexture, Category = "Interactive Storyboard|Scene", meta = ( AllowPrivateAccess = "true" ) )
    TObjectPtr<UTexture2D> BackgroundTexture;

    /** Color around the scene, when its ratio differs from the widget. */
    UPROPERTY( EditAnywhere, BlueprintGetter = GetBackgroundColor, BlueprintSetter = SetBackgroundColor, Category = "Interactive Storyboard|Scene", meta = ( AllowPrivateAccess = "true" ) )
    FLinearColor BackgroundColor { FLinearColor::Black };
};
