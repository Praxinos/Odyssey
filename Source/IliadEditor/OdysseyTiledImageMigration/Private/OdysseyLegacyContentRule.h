// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

struct FAssetData;

/**
 * One kind of content that an older version of Odyssey saved in a form this version converts: the objects owning
 * it, and the asset registry tag and value telling, without loading a package, that its owners were saved converted.
 */
struct FOdysseyLegacyContentRule
{
    /** The classes whose objects own the content. */
    TArray<const UClass*> OwnerClasses;

    /** The tag of the saved assets of a package whose owners are all converted. */
    FName ConvertedTag;

    /** The value saved with ConvertedTag: a package whose tag has another value is not converted. */
    FString ConvertedValue;

    /** Returns true when the content of an owner is in the converted form. Runs on any thread, during the save of the owner. */
    bool (*IsConverted)(const UObject& Owner) = nullptr;
};

namespace Odyssey::TiledImageMigration
{
/**
 * The asset registry tag of the textures whose raster layers store their content in tiled images.
 * A texture holding raster layers without it was saved before the tiled image storage.
 */
extern const FName RasterStorageTag;

/**
 * The asset registry tag of the assets whose animations were saved with an up to date image for every frame.
 * Its value names the renderer of the images, see FOdysseyFrameRendererVersion. An animation without it, or saved by
 * another renderer, loads with images to render again: a cook refuses it.
 */
extern const FName AnimationImagesTag;

/** Returns the rule of the raster layers of textures, converted once they store their content in tiled images. */
FOdysseyLegacyContentRule CreateRasterStorageRule();

/**
 * Returns the rule of the animations, converted once every frame has an up to date saved image.
 * It covers their raster cells: an animation is loaded, which converts its cells, before a save renders its images.
 */
FOdysseyLegacyContentRule CreateAnimationImagesRule();

/** Returns every rule of the conversion. */
TArray<FOdysseyLegacyContentRule> GetLegacyContentRules();

/** Returns true when one of the assets of a package has a tag with the given value. */
bool HasTagValue(TConstArrayView<FAssetData> PackageAssets, FName Tag, FStringView Value);
}
