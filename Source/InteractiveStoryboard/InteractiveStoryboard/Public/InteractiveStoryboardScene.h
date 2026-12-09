// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

#include "InteractiveStoryboardScene.generated.h"

class SBorder;
class SBox;
class SImage;
class UInteractiveStoryboardScene;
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

} // namespace InteractiveStoryboard
} // namespace Odyssey

/**
 * A scene of an interactive storyboard.
 *
 * Base class of the Widget Blueprints used as scenes. The scene builds
 * natively (in Slate) the hierarchy around the content of the
 * blueprint, so this hierarchy is not part of the asset:
 *
 *   Border (BackgroundColor, padding 0, fill)
 *   - Scale Box (scale to fit, padding 0, fill)
 *     - Size Box (size of the background, centered)
 *       - Overlay (padding 0, fill)
 *         - Image (BackgroundTexture, padding 0, fill)
 *         - Root widget of the blueprint (padding 0, fill)
 *
 * The root widget of the blueprint is a Canvas Panel by default: it
 * receives the widgets of the scene, at a free position and size.
 *
 * The size box has the size of the background texture, and the scale
 * box fits it into the available space. The widgets of the scene are
 * thus positioned and sized in background texture pixels, whatever
 * the screen resolution. A widget moved out of the background does not
 * change this size, so the scale of the scene stays the same.
 *
 * A scene ends by calling ExitScene() with one of its OutputValues.
 * It can also be interrupted without exit, by the subsystem playing
 * the scenes (another scene or board, a level change, ExitBoard()):
 * then OnSceneExited is not broadcast. To clean up what the scene
 * created (actors, variables, ...) however it ends, use Event Destruct
 * (NativeDestruct()), called when the scene is removed.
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

    /**
     * Return the size of a scene without background texture.
     *
     * It gives a reference space to place the widgets of the scene.
     */
    static FVector2D GetDefaultSceneSize();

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

    /**
     * Return the brush of the background image.
     *
     * It is built from the background texture, and takes its size.
     */
    const FSlateBrush& GetBackgroundBrush() const;

    /** Return the color around the scene. */
    UFUNCTION( BlueprintGetter )
    FLinearColor GetBackgroundColor() const;

    /** Set the color around the scene. */
    UFUNCTION( BlueprintSetter )
    void SetBackgroundColor( FLinearColor Color );

    //~ Begin UVisual
    virtual void ReleaseSlateResources( bool bReleaseChildren ) override;
    //~ End UVisual

protected:
    //~ Begin UWidget
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void SynchronizeProperties() override;
    //~ End UWidget

#if WITH_EDITOR
    //~ Begin UObject
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) override;
    //~ End UObject
#endif

private:
    /** Apply BackgroundTexture to the background image. */
    void UpdateBackgroundTexture();

    /** Apply BackgroundColor to the border. */
    void UpdateBackgroundColor();

public:
    /**
     * Event called when the scene exits.
     *
     * Receive the scene and the output value it exits with.
     *
     * Not called when the scene is interrupted without exit (replaced
     * by the subsystem, level change, ExitBoard()): clean up in Event
     * Destruct instead, called whenever the scene is removed.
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

    /** Brush of the background image, built from BackgroundTexture. */
    UPROPERTY( Transient )
    FSlateBrush BackgroundBrush;

    /** Brush of the border, a white box tinted with BackgroundColor. */
    FSlateBrush BorderBrush;

    /** Border filling the scene, colored with BackgroundColor. */
    TSharedPtr<SBorder> SceneBorder;

    /**
     * Box fixing the size of the scene to the size of the background.
     *
     * So the widgets of the user moved out of the scene never change its
     * size, which would change its scale.
     */
    TSharedPtr<SBox> SceneBox;

    /** Image displaying BackgroundBrush. */
    TSharedPtr<SImage> BackgroundImage;
};
