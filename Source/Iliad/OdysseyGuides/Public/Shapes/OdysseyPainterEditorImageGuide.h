// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Containers/StaticArray.h"
#include "Engine/EngineTypes.h"
#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorImageGuide.generated.h"

class UTexture2D;

/** Where an image guide takes its image from. */
UENUM()
enum class EOdysseyPainterEditorImageGuideSource : uint8
{
    /** A texture asset from the Content Browser. */
    Texture,
    /** An image file on disk, loaded when the guide loads. */
    File
};

/** Placement of an image guide at one instant. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorImageGuideState
{
    GENERATED_BODY()

    /** Linear interpolation from InA (Alpha = 0) to InB (Alpha = 1). */
    static FOdysseyPainterEditorImageGuideState Interpolate(const FOdysseyPainterEditorImageGuideState& InA, const FOdysseyPainterEditorImageGuideState& InB, double InAlpha);

    /** Unit directions of the image's X and Y axes, rotated by Angle. */
    void GetAxes(FVector2D& OutAxisX, FVector2D& OutAxisY) const;

    // Delta with LinearDeltaSensitivity makes the Details spin boxes drag linearly, by Delta per pixel.
    // Without them, an unbounded spin box drags faster the larger the value.

    /** Image center in texture pixels, from the top left corner of the texture. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Image", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D Center = FVector2D::ZeroVector;

    /** Image size relative to its own pixel size: at 1, one image pixel covers one texture pixel. */
    UPROPERTY(EditAnywhere, Category="Image", meta=(ClampMin="0.01", UIMin="0.01", Delta="0.01", LinearDeltaSensitivity="1"))
    float Scale = 1.0f;

    /** Image rotation in degrees around its center. */
    UPROPERTY(EditAnywhere, Category="Image", meta=(Delta="0.5", LinearDeltaSensitivity="1"))
    float Angle = 0.0f;
};

/** Image placement at a given animation frame. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorImageGuideKey
{
    GENERATED_BODY()

    /** Animation frame of the key. */
    UPROPERTY(EditAnywhere, Category="Key")
    int32 Frame = 0;

    /** How the state reaches the next key. */
    UPROPERTY(EditAnywhere, Category="Key")
    EOdysseyPainterEditorGuideKeyInterpolation Interpolation = EOdysseyPainterEditorGuideKeyInterpolation::Linear;

    /** Image placement at this frame. */
    UPROPERTY(EditAnywhere, Category="Key", meta=(ShowOnlyInnerProperties))
    FOdysseyPainterEditorImageGuideState State;
};

/** A visual guide showing a reference image over the texture, placed with a center, a scale and a rotation. Strokes never snap to it. */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorImageGuide : public UOdysseyPainterEditorGuide
{
    GENERATED_BODY()

public:
    /** Creates an image guide with its default name and snapping off. */
    UOdysseyPainterEditorImageGuide();
    /** Returns the image guide type. */
    virtual EOdysseyPainterEditorGuideType GetGuideType() const override;

    //UObject overrides
    /** Loads the image file of a File source. */
    virtual void PostLoad() override;
#if WITH_EDITOR
    /** Reloads the image file when Source or ImageFile changes. */
    virtual void PostEditChangeProperty(FPropertyChangedEvent& InPropertyChangedEvent) override;
    /** Reloads the image file, since an undo can change Source or ImageFile. */
    virtual void PostEditUndo() override;
#endif

    //UOdysseyPainterEditorGuide key overrides
    virtual void GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const override;
    virtual void AddKey(int32 InFrame) override;
    virtual void RemoveKey(int32 InFrame) override;
    virtual bool MoveKey(int32 InFromFrame, int32 InToFrame) override;
    virtual void SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation) override;

    //UOdysseyPainterEditorGuide state overrides
    virtual const UScriptStruct* GetStateStruct() const override;
    virtual void CopyStateAt(int32 InFrame, FStructOnScope& OutState) const override;
    virtual void SetStateAt(int32 InFrame, const FStructOnScope& InState) override;
    /** Only Off: an image has no shape for strokes to follow. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const override;
    /** Places the image at the texture center. */
    virtual void InitializeForTexture(const FVector2D& InTextureSize) override;

    /** Returns the image placement at InFrame. */
    FOdysseyPainterEditorImageGuideState Evaluate(int32 InFrame) const;
    /** Returns the placement to edit at InFrame: the default state without keys, otherwise the key at InFrame, created if missing. */
    FOdysseyPainterEditorImageGuideState& FindOrAddStateAt(int32 InFrame);

    /** Returns the image from the current source, or null if it is not set or failed to load. */
    UTexture2D* GetImage() const;
    /** Size of the image in its own pixels, or a placeholder size without image so that the guide stays editable. */
    FVector2D GetImageSize() const;
    /** Returns the image corners at InFrame in texture pixels: top left, top right, bottom right, bottom left. */
    TStaticArray<FVector2D, 4> GetCorners(int32 InFrame) const;

private:
    /** Loads ImageFile into FileTexture, or clears it if the source is not a file or the file cannot be read. */
    void LoadImageFile();

public:
    /** Whether the image comes from a texture asset or from a file on disk. Not animated. */
    UPROPERTY(EditAnywhere, Category="Image")
    EOdysseyPainterEditorImageGuideSource Source = EOdysseyPainterEditorImageGuideSource::Texture;

    /** Texture asset shown by the guide. Not animated. */
    UPROPERTY(EditAnywhere, Category="Image", meta=(EditCondition="Source == EOdysseyPainterEditorImageGuideSource::Texture", EditConditionHides))
    TObjectPtr<UTexture2D> Texture;

    /** Image file shown by the guide, stored as an absolute path. Not animated. */
    UPROPERTY(EditAnywhere, Category="Image", meta=(EditCondition="Source == EOdysseyPainterEditorImageGuideSource::File", EditConditionHides, FilePathFilter="Image files (*.png, *.jpg, *.jpeg, *.bmp, *.tga, *.exr)|*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.exr"))
    FFilePath ImageFile;

    /** Image placement used when the guide has no keys. The Guides panel customization replaces it if it has keys. */
    UPROPERTY(EditAnywhere, Category="Image")
    FOdysseyPainterEditorImageGuideState State;

    /** Animated image placement, sorted by frame, one key per frame. When not empty, it overrides State. Edited from the timeline. */
    UPROPERTY()
    TArray<FOdysseyPainterEditorImageGuideKey> Keys;

private:
    /** Texture loaded from ImageFile. Never saved: the file is read again when the guide loads. */
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> FileTexture;

    /** Size used without image, in texture pixels. */
    static constexpr double PlaceholderImageSize = 256.0;
};
