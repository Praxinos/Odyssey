// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationBakedFrame.h"

#if WITH_EDITORONLY_DATA
#include "Engine/Texture2D.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLog.h"

FOdysseyAnimationBakedFrame
FOdysseyAnimationBakedFrame::Create(const TNotNull<UObject*> Owner, const int32 Exposure, const TConstArrayView<FOdysseyRenderingCompositionEntry> RenderingComposition, const FIntPoint Size, FSharedBuffer Pixels)
{
    check(Pixels.GetSize() == static_cast<uint64>(Size.X) * Size.Y * sizeof(FColor));

    FOdysseyAnimationBakedFrame Frame;
    Frame.Exposure = Exposure;
    Frame.RenderingComposition = TArray<FOdysseyRenderingCompositionEntry>(RenderingComposition);
    Frame.Size = Size;
    Frame.Pixels.SetCompressionOptions(UE::Serialization::ECompressionOptions::Default);
    Frame.Pixels.UpdatePayload(MoveTemp(Pixels), Owner);
    return Frame;
}

TOptional<FOdysseyAnimationBakedFrame>
FOdysseyAnimationBakedFrame::CreateWithPixelsOf(const TNotNull<UObject*> Owner, const FOdysseyAnimationBakedFrame& Source, const int32 Exposure, const TConstArrayView<FOdysseyRenderingCompositionEntry> RenderingComposition)
{
    // In memory for a frame baked in this editor session: the buffer is shared, not copied.
    FSharedBuffer Pixels = Source.GetPixels();
    if (Pixels.IsNull())
    {
        return {};
    }

    return Create(Owner, Exposure, RenderingComposition, Source.Size, MoveTemp(Pixels));
}

TOptional<FOdysseyAnimationBakedFrame>
FOdysseyAnimationBakedFrame::CreateFromLegacyFrame(const TNotNull<UObject*> Owner, const FOdysseyAnimationFrame& LegacyFrame)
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

    const TArray<FOdysseyRenderingCompositionEntry> RenderingComposition = UE::OdysseyRendering::MakeUnrevisedComposition(LegacyFrame.RenderingComposition);
    return Create(Owner, LegacyFrame.Exposure, RenderingComposition, FIntPoint(SizeX, SizeY), MoveTemp(Pixels));
}

int32
FOdysseyAnimationBakedFrame::GetExposure() const
{
    return Exposure;
}

TConstArrayView<FOdysseyRenderingCompositionEntry>
FOdysseyAnimationBakedFrame::GetRenderingComposition() const
{
    return RenderingComposition;
}

FIntPoint
FOdysseyAnimationBakedFrame::GetSize() const
{
    return Size;
}

FSharedBuffer
FOdysseyAnimationBakedFrame::GetPixels() const
{
    TFuture<FSharedBuffer> Payload = Pixels.GetPayload();
    FSharedBuffer Buffer = Payload.Get();
    if (Buffer.IsNull())
    {
        UE_LOGF(LogOdysseyAnimation, Error, "The pixels of a baked frame of %dx%d cannot be loaded.", Size.X, Size.Y);
    }
    return Buffer;
}

void
FOdysseyAnimationBakedFrame::Serialize(FArchive& Ar, UObject* Owner)
{
    Ar << Exposure;

    // Only the ids are saved: revisions last one session, and a loaded image is never taken for a live one.
    TArray<FGuid> RenderingIds = UE::OdysseyRendering::GetRenderingIds(RenderingComposition);
    Ar << RenderingIds;
    if (Ar.IsLoading())
    {
        RenderingComposition = UE::OdysseyRendering::MakeUnrevisedComposition(RenderingIds);
    }

    Ar << Size;
    Pixels.Serialize(Ar, Owner);
}
#endif
