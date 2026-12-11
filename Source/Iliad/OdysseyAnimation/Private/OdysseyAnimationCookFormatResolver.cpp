// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCookFormatResolver.h"

#if WITH_EDITOR
#include "Engine/Texture2D.h"
#include "Interfaces/ITargetPlatform.h"
#include "Misc/DataDrivenPlatformInfoRegistry.h"
#include "TextureBuildUtilities.h"
#include "UObject/Package.h"

#include "OdysseyAnimationLog.h"

namespace UE::OdysseyAnimation::Private
{
/** The side, in pixels, of the texture a platform is asked its format for: the smallest size a platform compresses. */
constexpr int32 GFormatTemplateSize = 4;

/**
 * Creates the texture a platform is asked its format for: an sRGB color image without mips, as the images of an animation are.
 *
 * Its size never is the size of the animation: a platform does not compress a texture whose size is not a multiple of
 * four, while the images of an animation are padded to whole blocks.
 */
[[nodiscard]] UTexture2D*
CreateFormatTemplate(const FOdysseyAnimationCompression Compression, const EOdysseyAnimationCookAlpha Alpha)
{
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const Template = NewObject<UTexture2D>(TransientPackage, NAME_None, RF_Transient);
    Template->Source.Init(GFormatTemplateSize, GFormatTemplateSize, 1, 1, TSF_BGRA8);
    Template->SetModernSettingsForNewOrChangedTexture();
    Template->CompressionSettings = Compression.CompressionSettings;
    Template->CompressionQuality = Compression.CompressionQuality;
    Template->LossyCompressionAmount = Compression.LossyCompressionAmount;
    Template->SRGB = true;
    // With mips, the bias of a cook would bring the template under the smallest size a platform compresses.
    Template->MipGenSettings = TMGS_NoMipmaps;
    Template->DeferCompression = false;
    Template->VirtualTextureStreaming = false;
    // The template has no pixel to detect transparency from: the choice made over the images of the animation is forced.
    Template->CompressionNoAlpha = Alpha == EOdysseyAnimationCookAlpha::Dropped;
    Template->CompressionForceAlpha = Alpha == EOdysseyAnimationCookAlpha::Kept;
    return Template;
}
}

FOdysseyAnimationCookFormatResolver::FOdysseyAnimationCookFormatResolver(const FOdysseyAnimationCompression InDefaultCompression, const TMap<FName, FOdysseyAnimationCompression>& InPlatformCompression, const TMap<FName, FOdysseyAnimationCompression>& InProjectPlatformCompression)
    : DefaultCompression(InDefaultCompression)
    , PlatformCompression(InPlatformCompression)
    , ProjectPlatformCompression(InProjectPlatformCompression)
{
}

TOptional<FOdysseyAnimationCookFormat>
FOdysseyAnimationCookFormatResolver::Resolve(const FStringView OwnerName, const TNotNull<const ITargetPlatform*> Platform, const EOdysseyAnimationCookAlpha Alpha) const
{
    // Creates an object, and the engine reads the device profile of the platform.
    check(IsInGameThread());

    const FOdysseyAnimationCompression Compression = FindCompression(Platform);
    UTexture2D* const Template = UE::OdysseyAnimation::Private::CreateFormatTemplate(Compression, Alpha);

    TArray<TArray<FTextureBuildSettings>> SettingsPerFormatPerLayer;
    Template->GetTargetPlatformBuildSettings(Platform, SettingsPerFormatPerLayer);
    // The template only carries the settings to the platform: its source goes at the next garbage collection.
    Template->MarkAsGarbage();

    FOdysseyAnimationCookFormat Format;
    Format.Alpha = Alpha;
    if (SettingsPerFormatPerLayer.IsEmpty())
    {
        // A platform that draws nothing, such as a server.
        return Format;
    }

    const FString PlatformName = Platform->PlatformName();
    if (SettingsPerFormatPerLayer.Num() > 1)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be cooked for %ls: the platform takes %d texture formats, and an animation is cooked to one.", OwnerName.Len(), OwnerName.GetData(), *PlatformName, SettingsPerFormatPerLayer.Num());
        return {};
    }

    // Every setting the platform resolved is kept; only the name loses the prefix of the platform, which the encoders
    // do not know. The prefix of an alternate encoder stays: it names the encoder.
    Format.BuildSettings = SettingsPerFormatPerLayer[0][0];
    const FName FormatName = UE::TextureBuildUtilities::TextureFormatRemovePlatformPrefixFromName(Format.BuildSettings.TextureFormatName);
    Format.BuildSettings.TextureFormatName = FormatName;
    Format.BuildSettings.BaseTextureFormatName = FormatName;

    const bool bKeepsAlpha = Alpha == EOdysseyAnimationCookAlpha::Kept;
    Format.PixelFormat = UE::TextureBuildUtilities::GetOutputPixelFormatWithFallback(Format.BuildSettings, bKeepsAlpha);
    if (Format.PixelFormat == PF_Unknown)
    {
        const FString FormatNameString = FormatName.ToString();
        UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be cooked for %ls: no texture encoder is available for the format %ls.", OwnerName.Len(), OwnerName.GetData(), *PlatformName, *FormatNameString);
        return {};
    }
    return Format;
}

FOdysseyAnimationCompression
FOdysseyAnimationCookFormatResolver::FindCompression(const TNotNull<const ITargetPlatform*> Platform) const
{
    const FString IniPlatformName = Platform->IniPlatformName();
    const FName PlatformName(*IniPlatformName);
    const FName GroupName = Platform->GetPlatformInfo().PlatformGroupName;

    // The animation first, then the project; in each, the platform before its group.
    const TMap<FName, FOdysseyAnimationCompression>* const EntrySets[] = { &PlatformCompression, &ProjectPlatformCompression };
    for (const TMap<FName, FOdysseyAnimationCompression>* const Entries : EntrySets)
    {
        const FOdysseyAnimationCompression* const PlatformEntry = Entries->Find(PlatformName);
        if (PlatformEntry != nullptr)
        {
            return *PlatformEntry;
        }

        if (GroupName.IsNone())
        {
            continue;
        }

        const FOdysseyAnimationCompression* const GroupEntry = Entries->Find(GroupName);
        if (GroupEntry != nullptr)
        {
            return *GroupEntry;
        }
    }
    return DefaultCompression;
}
#endif
