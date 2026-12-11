// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationImage.h"

#if WITH_EDITORONLY_DATA
#include "Algo/Compare.h"
#include "Compression/CompressedBuffer.h"
#include "Compression/OodleDataCompression.h"
#include "Engine/Texture2D.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLog.h"

FOdysseyAnimationImage
FOdysseyAnimationImage::Create(const TNotNull<UObject*> Owner, const FIntPoint Size, FSharedBuffer Pixels, const EOdysseyAnimationImageState State)
{
    check(Pixels.GetSize() == static_cast<uint64>(Size.X) * Size.Y * sizeof(FColor));

    FOdysseyAnimationImage Image;
    Image.Size = Size;
    Image.State = State;
    const FMemoryView PixelsView = Pixels.GetView();
    Image.bHasAlpha = HasTransparentPixel(PixelsView);
    Image.CompressPixelsAtSave();
    Image.Pixels.UpdatePayload(MoveTemp(Pixels), Owner);
    return Image;
}

TOptional<FOdysseyAnimationImage>
FOdysseyAnimationImage::CreateFromLegacyFrame(const TNotNull<UObject*> Owner, const FOdysseyAnimationFrame& LegacyFrame)
{
    UTexture2D* Texture = LegacyFrame.Texture;
    if (!Texture)
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: a legacy frame has no texture.", *Owner->GetPathName());
        return {};
    }

    const ETextureSourceFormat Format = Texture->Source.GetFormat();
    if (Format != TSF_BGRA8)
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: the source of the legacy frame texture is not BGRA8 (format %d).", *Texture->GetPathName(), static_cast<int32>(Format));
        return {};
    }

    const int32 SizeX = Texture->Source.GetSizeX();
    const int32 SizeY = Texture->Source.GetSizeY();
    const int64 NumBytes = Texture->Source.CalcMipSize(0);
    const uint8* MipData = Texture->Source.LockMipReadOnly(0);
    if (!MipData)
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: the source of the legacy frame texture cannot be read.", *Texture->GetPathName());
        return {};
    }

    FSharedBuffer Pixels = FSharedBuffer::Clone(MipData, NumBytes);
    Texture->Source.UnlockMip(0);

    // Nothing tells which renderer and which content the texture was rendered from.
    return Create(Owner, FIntPoint(SizeX, SizeY), MoveTemp(Pixels), EOdysseyAnimationImageState::Stale);
}

FIntPoint
FOdysseyAnimationImage::GetSize() const
{
    return Size;
}

FSharedBuffer
FOdysseyAnimationImage::GetPixels() const
{
    TFuture<FSharedBuffer> Payload = Pixels.GetPayload();
    FSharedBuffer Buffer = Payload.Get();
    if (Buffer.IsNull())
    {
        const FIoHash& PayloadId = Pixels.GetPayloadId();
        const FString PayloadName = LexToString(PayloadId);
        UE_LOGF(LogOdysseyAnimation, Error, "The pixels of an animation image of %dx%d cannot be loaded (payload %ls).", Size.X, Size.Y, *PayloadName);
    }
    return Buffer;
}

EOdysseyAnimationImageState
FOdysseyAnimationImage::GetState() const
{
    return State;
}

FIoHash
FOdysseyAnimationImage::GetPixelsHash() const
{
    // The payload id is the hash of the pixels.
    return Pixels.GetPayloadId();
}

bool
FOdysseyAnimationImage::HasAlpha() const
{
    return bHasAlpha;
}

bool
FOdysseyAnimationImage::HasSamePixelsAs(const FOdysseyAnimationImage& Other) const
{
    // The payload id is the hash of the pixels.
    const FIoHash& PixelsHash = Pixels.GetPayloadId();
    const FIoHash& OtherPixelsHash = Other.Pixels.GetPayloadId();
    return Size == Other.Size && PixelsHash == OtherPixelsHash;
}

bool
FOdysseyAnimationImage::IsRenderedFrom(const TConstArrayView<FOdysseyRenderingCompositionEntry> Composition) const
{
    if (State != EOdysseyAnimationImageState::UpToDate)
    {
        return false;
    }

    return References.ContainsByPredicate([Composition](const TArray<FOdysseyRenderingCompositionEntry>& Reference) -> bool
    {
        return Algo::Compare(Reference, Composition);
    });
}

bool
FOdysseyAnimationImage::HasReference() const
{
    return !References.IsEmpty();
}

void
FOdysseyAnimationImage::AddReference(const TConstArrayView<FOdysseyRenderingCompositionEntry> Composition)
{
    State = EOdysseyAnimationImageState::UpToDate;
    References.Emplace(Composition);
}

void
FOdysseyAnimationImage::DropReferences()
{
    References.Reset();
}

void
FOdysseyAnimationImage::MarkStale()
{
    State = EOdysseyAnimationImageState::Stale;
    References.Reset();
}

void
FOdysseyAnimationImage::Serialize(FArchive& Ar, UObject* Owner)
{
    Ar << Size;

    uint8 SavedState = static_cast<uint8>(State);
    Ar << SavedState;
    if (Ar.IsLoading())
    {
        // A state this version does not know is not trusted.
        State = EOdysseyAnimationImageState::Stale;
        if (SavedState == static_cast<uint8>(EOdysseyAnimationImageState::UpToDate))
        {
            State = EOdysseyAnimationImageState::UpToDate;
        }

        References.Reset();
    }

    // Saved rather than found again from the pixels: a cook reads it without loading them.
    uint8 SavedHasAlpha = bHasAlpha ? 1 : 0;
    Ar << SavedHasAlpha;
    if (Ar.IsLoading())
    {
        bHasAlpha = SavedHasAlpha != 0;
    }

    Pixels.Serialize(Ar, Owner);
    if (Ar.IsLoading())
    {
        // The payload loads the compression flag of its file, which a save would otherwise write again.
        CompressPixelsAtSave();
    }
}

bool
FOdysseyAnimationImage::HasTransparentPixel(const FMemoryView Pixels)
{
    const FColor* const Colors = static_cast<const FColor*>(Pixels.GetData());
    const int32 NumColors = static_cast<int32>(Pixels.GetSize() / sizeof(FColor));
    const TConstArrayView<FColor> ColorsView(Colors, NumColors);
    for (const FColor Color : ColorsView)
    {
        if (Color.A != 255)
        {
            return true;
        }
    }
    return false;
}

void
FOdysseyAnimationImage::CompressPixelsAtSave()
{
    // The compressor is named: ECompressionOptions::Default leaves the payload uncompressed in the package file.
    Pixels.SetCompressionOptions(ECompressedBufferCompressor::Mermaid, ECompressedBufferCompressionLevel::VeryFast);
}
#endif
