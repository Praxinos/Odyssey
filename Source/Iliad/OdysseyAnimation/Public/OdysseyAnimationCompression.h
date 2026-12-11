// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureDefines.h"

#include "OdysseyAnimationCompression.generated.h"

/**
 * Groups the texture compression settings the images of an animation are cooked with for one platform.
 *
 * The settings are those of UTexture: a platform turns them into its own block format the way it does for a texture.
 */
USTRUCT()
struct FOdysseyAnimationCompression
{
    GENERATED_BODY()

#if WITH_EDITORONLY_DATA
    /** The kind of compression; limited to the kinds that suit an sRGB color image. */
    UPROPERTY(EditAnywhere, Category="Compression", meta=(ValidEnumValues="TC_Default, TC_BC7, TC_EditorIcon"))
    TEnumAsByte<TextureCompressionSettings> CompressionSettings = TC_Default;

    /** The size of the ASTC blocks, on the platforms that compress to ASTC. */
    UPROPERTY(EditAnywhere, Category="Compression", meta=(DisplayName="ASTC Compression Quality"))
    TEnumAsByte<ETextureCompressionQuality> CompressionQuality = TCQ_Default;

    /** How much quality the encoder trades for a smaller size on disk, on the encoders that can. */
    UPROPERTY(EditAnywhere, Category="Compression")
    TEnumAsByte<ETextureLossyCompressionAmount> LossyCompressionAmount = TLCA_Default;
#endif
};
