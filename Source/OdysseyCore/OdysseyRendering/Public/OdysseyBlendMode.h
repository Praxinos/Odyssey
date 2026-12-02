// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Misc/EnumRange.h"
#include "OdysseyBlendMode.generated.h"

/**
 * EOdysseyColorBlendMode
 * Only defines the Color channels part of pixel blending.
 * Which means no, it affects everything but transparency
 */

UENUM( BlueprintType )
enum class EOdysseyColorBlendMode : uint8
{
    Normal,
    Behind,

    Top,
    Back,

    Darken,
    Multiply,
    ColorBurn,
    LinearBurn,
    DarkerColor,

    Lighten,
    Screen,
    ColorDodge,
    LinearDodge,
    LighterColor,

    Overlay,
    SoftLight,
    HardLight,
    VividLight,
    LinearLight,
    PinLight,
    HardMix,

    Phoenix,
    Reflect,
    Glow,

    Difference,
    Exclusion,
    Add,
    Substract,
    Divide,
    Average,
    Negation,

    Hue,
    Saturation,
    Color,
    Luminosity,

    PartialDerivative,
    WhiteOut,
    AngleCorrected,

    Dissolve,
    BayerDither8x8,

    ColorBlendMode_Count      UMETA(Hidden)
};

ENUM_RANGE_BY_COUNT(EOdysseyColorBlendMode, EOdysseyColorBlendMode::ColorBlendMode_Count)

/**
 * EOdysseyAlphaBlendMode
 * Only defines the Alpha channel part of pixel blending.
 * Which means no, it affects only transparency
 */

UENUM( BlueprintType )
enum class EOdysseyAlphaBlendMode : uint8
{
    Normal,

    Erase,

    Top,
    Back,

    Substract,
    Add,
    Multiply,

    Min,
    Max,

    /** The source alpha where Dissolve draws the pixel, else the backdrop alpha. */
    Dissolve,
    /** The source alpha where BayerDither8x8 draws the pixel, else the backdrop alpha. */
    BayerDither8x8,

    /** Opaque where Dissolve draws the pixel, else the backdrop alpha, as Photoshop dissolves. */
    DissolveOpaque,
    /** Opaque where BayerDither8x8 draws the pixel, else the backdrop alpha. */
    BayerDither8x8Opaque,

    AlphaBlendMode_Count      UMETA(Hidden)
};

ENUM_RANGE_BY_COUNT(EOdysseyAlphaBlendMode, EOdysseyAlphaBlendMode::AlphaBlendMode_Count)

/**
 * EOdysseyBlendMode defines common Blending modes
 * Each Blend Mode is actually a composition of :
 * - 1 EOdysseyColorBlendMode
 * - 1 EOdysseyAlphaBlendMode
 *
 * Tip :
 * To use only some enum values use :
 * - UPROPERTY(meta=(ValidEnumValues="[EnumValues]"))
 * - UPROPERTY(meta=(InvalidEnumValues="[EnumValues]"))
 * - UPROPERTY(meta=(GetRestrictedEnumValues="[FunctionName]"))
 */

UENUM( BlueprintType )
enum class EOdysseyBlendMode : uint8
{
    Normal,
    Behind,

    Erase,
    Stencil,

    Darken,
    Multiply,
    ColorBurn,
    LinearBurn,
    DarkerColor,

    Lighten,
    Screen,
    ColorDodge,
    LinearDodge,
    LighterColor,

    Overlay,
    SoftLight,
    HardLight,
    VividLight,
    LinearLight,
    PinLight,
    HardMix,

    Phoenix,
    Reflect,
    Glow,

    Difference,
    Exclusion,
    Add,
    Substract,
    Divide,
    Average,
    Negation,

    Hue,
    Saturation,
    Color,
    Luminosity,

    PartialDerivative,
    WhiteOut,
    AngleCorrected,

    Dissolve,
    BayerDither8x8,

    BlendMode_Count      UMETA(Hidden)
};

ENUM_RANGE_BY_COUNT(EOdysseyBlendMode, EOdysseyBlendMode::BlendMode_Count)

ODYSSEYRENDERING_API EOdysseyColorBlendMode GetColorBlendModeFromBlendMode(EOdysseyBlendMode InBlendMode);
ODYSSEYRENDERING_API EOdysseyAlphaBlendMode GetAlphaBlendModeFromBlendMode(EOdysseyBlendMode InBlendMode);

/** How a source is blended over a background. */
struct FOdysseyBlendSettings
{
    /** Blends the color channels. */
    EOdysseyColorBlendMode Color = EOdysseyColorBlendMode::Normal;
    /** Blends the alpha channel. */
    EOdysseyAlphaBlendMode Alpha = EOdysseyAlphaBlendMode::Normal;
    /** Scales the alpha of the source, in [0, 1]. */
    float Opacity = 1.f;
};

/**
 * Returns the settings that blend as ULIS does with the given modes: ULIS has no Dissolve or BayerDither8x8 alpha mode,
 * opaque or not, so those become the color mode and the alpha mode is Normal. Every other mode is kept.
 */
ODYSSEYRENDERING_API FOdysseyBlendSettings MakeULISCompatibleBlendSettings(EOdysseyColorBlendMode InColor, EOdysseyAlphaBlendMode InAlpha, float InOpacity);
