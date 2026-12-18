// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationImageCompressor.h"

#if WITH_EDITOR
#include "DerivedDataCache.h"
#include "DerivedDataRequestOwner.h"
#include "DerivedDataValue.h"
#include "ImageCore.h"
#include "Interfaces/ITextureFormat.h"
#include "Interfaces/ITextureFormatManagerModule.h"
#include "TextureCompressorModule.h"
#include "TextureFormatManager.h"

#include "OdysseyAnimationCookFormat.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationLog.h"

namespace UE::OdysseyAnimation::Private
{
/**
 * Identifies the layout of a cached block and the way the compressor builds it.
 * Change it whenever the bytes the compressor gives for the same image and format change, such as the padding.
 */
const FGuid GCompressedImageLayoutId(0x3C9E57A1, 0x64B24F0D, 0x9A1787C2, 0xE05D41B6);

/** Returns the encoder of a format, or null, with an error logged, when no encoder knows the format. */
[[nodiscard]] const ITextureFormat*
FindEncoder(const FOdysseyAnimationCookFormat& Format, const FStringView DebugName)
{
    ITextureFormatManagerModule* const FormatManager = GetTextureFormatManager();
    const FName FormatName = Format.BuildSettings.TextureFormatName;
    const ITextureFormat* Encoder = nullptr;
    if (FormatManager != nullptr)
    {
        Encoder = FormatManager->FindTextureFormat(FormatName);
    }

    if (Encoder == nullptr)
    {
        const FString FormatNameString = FormatName.ToString();
        UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be compressed: no texture encoder is available for the format %ls.", DebugName.Len(), DebugName.GetData(), *FormatNameString);
    }
    return Encoder;
}

/** Creates the BGRA8 sRGB image of the pixels, then of their last column and last row repeated up to Extent. */
[[nodiscard]] FImage
CreatePaddedImage(const FMemoryView Pixels, const FIntPoint Size, const FIntPoint Extent)
{
    FImage Image;
    Image.Init(Extent.X, Extent.Y, ERawImageFormat::BGRA8, EGammaSpace::sRGB);

    const FColor* const SourceColors = static_cast<const FColor*>(Pixels.GetData());
    const TArrayView64<FColor> PaddedColors = Image.AsBGRA8();
    FColor* const PaddedData = PaddedColors.GetData();
    const SIZE_T NumRowBytes = static_cast<SIZE_T>(Size.X) * sizeof(FColor);
    for (int32 Row = 0; Row < Extent.Y; Row++)
    {
        const int32 SourceRow = FMath::Min(Row, Size.Y - 1);
        const FColor* const SourceRowColors = SourceColors + static_cast<int64>(SourceRow) * Size.X;
        FColor* const PaddedRowColors = PaddedData + static_cast<int64>(Row) * Extent.X;
        FMemory::Memcpy(PaddedRowColors, SourceRowColors, NumRowBytes);

        const FColor LastColor = SourceRowColors[Size.X - 1];
        for (int32 Column = Size.X; Column < Extent.X; Column++)
        {
            PaddedRowColors[Column] = LastColor;
        }
    }
    return Image;
}

/**
 * Creates the image an encoder receives: the padded pixels, in the only format every encoder takes unless the
 * encoder says it takes others.
 */
[[nodiscard]] FImage
CreateEncoderImage(const ITextureFormat& Encoder, const FName FormatName, const FMemoryView Pixels, const FIntPoint Size, const FIntPoint Extent)
{
    FImage PaddedImage = CreatePaddedImage(Pixels, Size, Extent);
    if (Encoder.CanAcceptNonF32Source(FormatName))
    {
        return PaddedImage;
    }

    FImage LinearImage;
    PaddedImage.CopyTo(LinearImage, ERawImageFormat::RGBA32F, EGammaSpace::Linear);
    return LinearImage;
}

/** Returns the block the cache has for a key, or a null buffer when it has none of the expected size or when the policy does not query the cache. */
[[nodiscard]] FSharedBuffer
FindCachedBlock(const UE::DerivedData::FCacheKey& Key, const uint64 ExpectedSize, const FStringView DebugName, const UE::DerivedData::ECachePolicy CachePolicy)
{
    if (!EnumHasAnyFlags(CachePolicy, UE::DerivedData::ECachePolicy::Query))
    {
        return FSharedBuffer();
    }

    UE::DerivedData::FCacheGetValueRequest Request;
    Request.Name = DebugName;
    Request.Key = Key;
    Request.Policy = CachePolicy;
    const TConstArrayView<UE::DerivedData::FCacheGetValueRequest> Requests = MakeArrayView(&Request, 1);

    FSharedBuffer Block;
    UE::DerivedData::FRequestOwner Owner(UE::DerivedData::EPriority::Blocking);
    UE::DerivedData::ICache& Cache = UE::DerivedData::GetCache();
    Cache.GetValue(
        Requests,
        Owner,
        [&Block](UE::DerivedData::FCacheGetValueResponse&& Response) -> void
        {
            if (Response.Status == UE::DerivedData::EStatus::Ok)
            {
                const FCompressedBuffer& Data = Response.Value.GetData();
                Block = Data.Decompress();
            }
        });
    Owner.Wait();

    if (Block.IsNull())
    {
        return FSharedBuffer();
    }

    const uint64 BlockSize = Block.GetSize();
    if (BlockSize != ExpectedSize)
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%.*ls: the cached block has %llu bytes instead of %llu; the image is compressed again.", DebugName.Len(), DebugName.GetData(), BlockSize, ExpectedSize);
        return FSharedBuffer();
    }
    return Block;
}

/** Stores a block in the cache, unless the policy does not store in it; the store completes in the background. */
void
StoreCachedBlock(const UE::DerivedData::FCacheKey& Key, const FSharedBuffer& Block, const FStringView DebugName, const UE::DerivedData::ECachePolicy CachePolicy)
{
    if (!EnumHasAnyFlags(CachePolicy, UE::DerivedData::ECachePolicy::Store))
    {
        return;
    }

    UE::DerivedData::FCachePutValueRequest Request;
    Request.Name = DebugName;
    Request.Key = Key;
    Request.Value = UE::DerivedData::FValue::Compress(Block);
    // As the default policy of a put request does, the data of a value the cache already has is not fetched.
    Request.Policy = CachePolicy | UE::DerivedData::ECachePolicy::SkipData;
    const TConstArrayView<UE::DerivedData::FCachePutValueRequest> Requests = MakeArrayView(&Request, 1);

    UE::DerivedData::FRequestOwner Owner(UE::DerivedData::EPriority::Normal);
    UE::DerivedData::ICache& Cache = UE::DerivedData::GetCache();
    Cache.PutValue(Requests, Owner);
    Owner.KeepAlive();
}
}

FIntPoint
FOdysseyAnimationImageCompressor::GetBlockAlignedExtent(const FIntPoint Size, const EPixelFormat PixelFormat)
{
    const FPixelFormatInfo& FormatInfo = GPixelFormats[PixelFormat];
    const int32 BlockSizeX = FormatInfo.BlockSizeX;
    const int32 BlockSizeY = FormatInfo.BlockSizeY;
    const int32 ExtentX = FMath::DivideAndRoundUp(Size.X, BlockSizeX) * BlockSizeX;
    const int32 ExtentY = FMath::DivideAndRoundUp(Size.Y, BlockSizeY) * BlockSizeY;
    return FIntPoint(ExtentX, ExtentY);
}

TOptional<UE::DerivedData::FCacheKey>
FOdysseyAnimationImageCompressor::CreateCacheKey(const FIoHash PixelsHash, const FIntPoint Size, const FOdysseyAnimationCookFormat& Format)
{
    check(Format.HasImages());

    const ITextureFormat* const Encoder = UE::OdysseyAnimation::Private::FindEncoder(Format, TEXTVIEW("An animation image"));
    if (Encoder == nullptr)
    {
        return {};
    }

    const FTextureBuildSettings& Settings = Format.BuildSettings;
    const FIntPoint Extent = GetBlockAlignedExtent(Size, Format.PixelFormat);
    const FIntVector3 Mip0Dimensions(Extent.X, Extent.Y, 1);
    const uint16 EncoderVersion = Encoder->GetVersion(Settings.TextureFormatName, &Settings);
    // The encoder's own key: an encoder with several versions or modes names the one it uses there.
    const FString EncoderKey = Encoder->GetDerivedDataKeyString(Settings, 1, Mip0Dimensions);
    const FString LayoutId = UE::OdysseyAnimation::Private::GCompressedImageLayoutId.ToString(EGuidFormats::Digits);
    const int32 KeepsAlpha = static_cast<int32>(Format.Alpha == EOdysseyAnimationCookAlpha::Kept);

    TStringBuilder<512> Key;
    Key << LayoutId;
    Key << TEXT('_') << PixelsHash;
    Key << TEXT('_') << Size.X << TEXT('x') << Size.Y;
    Key << TEXT('_') << Extent.X << TEXT('x') << Extent.Y;
    Key << TEXT('_') << Settings.TextureFormatName;
    Key << TEXT('_') << static_cast<int32>(Format.PixelFormat);
    Key << TEXT('_') << static_cast<int32>(EncoderVersion);
    Key << TEXT('_') << EncoderKey;
    Key << TEXT('_') << KeepsAlpha;
    Key << TEXT('_') << Settings.CompressionQuality;
    Key << TEXT('_') << Settings.LossyCompressionAmount;
    Key << TEXT('_') << Settings.OodleTextureSdkVersion;
    Key << TEXT('_') << static_cast<int32>(Settings.OodleRDO);
    Key << TEXT('_') << static_cast<int32>(Settings.OodleEncodeEffort);
    Key << TEXT('_') << static_cast<int32>(Settings.OodleUniversalTiling);
    Key << TEXT('_') << static_cast<int32>(Settings.bOodleUsesRDO);
    Key << TEXT('_') << static_cast<int32>(Settings.bOodlePreserveExtremes);
    Key << TEXT('_') << Settings.AstcEncVersion;

    const FStringView KeyText = Key.ToView();
    const FTCHARToUTF8 Utf8Key(KeyText);
    const ANSICHAR* const KeyData = Utf8Key.Get();
    const int32 KeyLength = Utf8Key.Length();
    const FMemoryView KeyView = MakeMemoryView(KeyData, KeyLength);

    UE::DerivedData::FCacheKey CacheKey;
    CacheKey.Bucket = UE::DerivedData::FCacheBucket(TEXTVIEW("OdysseyAnimationImage"));
    CacheKey.Hash = FIoHash::HashBuffer(KeyView);
    return CacheKey;
}

FSharedBuffer
FOdysseyAnimationImageCompressor::Compress(const FOdysseyAnimationImage& Image, const FOdysseyAnimationCookFormat& Format, const FStringView DebugName, const UE::DerivedData::ECachePolicy CachePolicy)
{
    check(Format.HasImages());

    const FIntPoint Size = Image.GetSize();
    const FIoHash PixelsHash = Image.GetPixelsHash();
    const TOptional<UE::DerivedData::FCacheKey> Key = CreateCacheKey(PixelsHash, Size, Format);
    if (!Key.IsSet())
    {
        return FSharedBuffer();
    }

    const FIntPoint Extent = GetBlockAlignedExtent(Size, Format.PixelFormat);
    const uint64 BlockSize = GPixelFormats[Format.PixelFormat].Get2DImageSizeInBytes(Extent.X, Extent.Y);
    const FSharedBuffer CachedBlock = UE::OdysseyAnimation::Private::FindCachedBlock(*Key, BlockSize, DebugName, CachePolicy);
    if (!CachedBlock.IsNull())
    {
        return CachedBlock;
    }

    // The pixels are loaded only on a cache miss; a failed load logs its own error.
    const FSharedBuffer Pixels = Image.GetPixels();
    if (Pixels.IsNull())
    {
        return FSharedBuffer();
    }

    const FMemoryView PixelsView = Pixels.GetView();
    const FSharedBuffer Block = CompressPixels(PixelsView, Size, Format, DebugName);
    if (!Block.IsNull())
    {
        UE::OdysseyAnimation::Private::StoreCachedBlock(*Key, Block, DebugName, CachePolicy);
    }
    return Block;
}

FSharedBuffer
FOdysseyAnimationImageCompressor::CompressPixels(const FMemoryView Pixels, const FIntPoint Size, const FOdysseyAnimationCookFormat& Format, const FStringView DebugName)
{
    check(Format.HasImages());

    const uint64 NumPixelBytes = static_cast<uint64>(Size.X) * static_cast<uint64>(Size.Y) * sizeof(FColor);
    const uint64 NumGivenBytes = Pixels.GetSize();
    if (Size.X <= 0 || Size.Y <= 0 || NumGivenBytes != NumPixelBytes)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be compressed: %llu bytes are not a BGRA8 image of %dx%d.", DebugName.Len(), DebugName.GetData(), NumGivenBytes, Size.X, Size.Y);
        return FSharedBuffer();
    }

    const ITextureFormat* const Encoder = UE::OdysseyAnimation::Private::FindEncoder(Format, DebugName);
    if (Encoder == nullptr)
    {
        return FSharedBuffer();
    }

    // The encoder may consume its input and appends to its output: both are created for this call.
    const FName FormatName = Format.BuildSettings.TextureFormatName;
    const FIntPoint Extent = GetBlockAlignedExtent(Size, Format.PixelFormat);
    FImage EncoderImage = UE::OdysseyAnimation::Private::CreateEncoderImage(*Encoder, FormatName, Pixels, Size, Extent);
    const FIntVector3 Mip0Dimensions(Extent.X, Extent.Y, 1);
    const bool bKeepsAlpha = Format.Alpha == EOdysseyAnimationCookAlpha::Kept;
    // The struct has no constructor, and a failing encoder may leave its fields untouched.
    FCompressedImage2D CompressedImage{};
    const bool bIsCompressed = Encoder->CompressImage(EncoderImage, Format.BuildSettings, Mip0Dimensions, 1, 0, 1, DebugName, bKeepsAlpha, CompressedImage);
    if (!bIsCompressed)
    {
        const FString FormatNameString = FormatName.ToString();
        UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be compressed: the encoder of the format %ls failed.", DebugName.Len(), DebugName.GetData(), *FormatNameString);
        return FSharedBuffer();
    }

    const uint64 BlockSize = GPixelFormats[Format.PixelFormat].Get2DImageSizeInBytes(Extent.X, Extent.Y);
    const uint64 CompressedSize = static_cast<uint64>(CompressedImage.RawData.Num());
    if (CompressedImage.PixelFormat != Format.PixelFormat || CompressedSize != BlockSize)
    {
        const TCHAR* const ExpectedFormatName = GetPixelFormatString(Format.PixelFormat);
        const TCHAR* const CompressedFormatName = GetPixelFormatString(CompressedImage.PixelFormat);
        UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be compressed: the encoder gave %llu bytes of %ls for %llu bytes of %ls.", DebugName.Len(), DebugName.GetData(), CompressedSize, CompressedFormatName, BlockSize, ExpectedFormatName);
        return FSharedBuffer();
    }
    return MakeSharedBufferFromArray(MoveTemp(CompressedImage.RawData));
}
#endif
