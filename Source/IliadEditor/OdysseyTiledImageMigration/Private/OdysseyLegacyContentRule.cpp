// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyLegacyContentRule.h"

#include "AssetRegistry/AssetData.h"

#include "LayerStack/OdysseyTextureLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyFrameRendererVersion.h"

namespace UE::OdysseyTiledImageMigration::Private
{
/** The value of the raster storage tag: the storage of the raster content. */
constexpr FStringView RasterStorageTiledImage = TEXTVIEW("TiledImage");

/** A loaded raster layer always holds a tiled image: its legacy content is converted when it is loaded. */
bool IsRasterLayerConverted(const UObject& Owner)
{
    return true;
}

/** An animation is converted when a cook accepts its saved images. */
bool IsAnimationConverted(const UObject& Owner)
{
    const UOdysseyAnimation* const Animation = CastChecked<UOdysseyAnimation>(&Owner);
    return Animation->AreAllImagesUpToDate();
}
}

namespace Odyssey::TiledImageMigration
{
const FName RasterStorageTag(TEXT("OdysseyRasterStorage"));
const FName AnimationImagesTag(TEXT("OdysseyAnimationImages"));

FOdysseyLegacyContentRule CreateRasterStorageRule()
{
    const UClass* const LayerClass = UOdysseyTextureLayerImageRaster::StaticClass();
    FOdysseyLegacyContentRule Rule;
    Rule.OwnerClasses = { LayerClass };
    Rule.ConvertedTag = RasterStorageTag;
    Rule.ConvertedValue = FString(UE::OdysseyTiledImageMigration::Private::RasterStorageTiledImage);
    Rule.IsConverted = &UE::OdysseyTiledImageMigration::Private::IsRasterLayerConverted;
    return Rule;
}

FOdysseyLegacyContentRule CreateAnimationImagesRule()
{
    const UClass* const AnimationClass = UOdysseyAnimation::StaticClass();
    // Images saved by another renderer load stale: the value tells them apart without loading the package.
    const FGuid RendererVersion = FOdysseyFrameRendererVersion::GetCurrent();
    FOdysseyLegacyContentRule Rule;
    Rule.OwnerClasses = { AnimationClass };
    Rule.ConvertedTag = AnimationImagesTag;
    Rule.ConvertedValue = RendererVersion.ToString(EGuidFormats::Digits);
    Rule.IsConverted = &UE::OdysseyTiledImageMigration::Private::IsAnimationConverted;
    return Rule;
}

TArray<FOdysseyLegacyContentRule> GetLegacyContentRules()
{
    FOdysseyLegacyContentRule RasterStorageRule = CreateRasterStorageRule();
    FOdysseyLegacyContentRule AnimationImagesRule = CreateAnimationImagesRule();
    TArray<FOdysseyLegacyContentRule> Rules;
    Rules.Add(MoveTemp(RasterStorageRule));
    Rules.Add(MoveTemp(AnimationImagesRule));
    return Rules;
}

bool HasTagValue(TConstArrayView<FAssetData> PackageAssets, const FName Tag, const FStringView Value)
{
    FString AssetValue;
    for (const FAssetData& Asset : PackageAssets)
    {
        if (Asset.GetTagValue(Tag, AssetValue) && AssetValue == Value)
        {
            return true;
        }
    }
    return false;
}
}
