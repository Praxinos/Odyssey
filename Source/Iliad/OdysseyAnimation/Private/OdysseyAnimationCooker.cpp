// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCooker.h"

#if WITH_EDITOR
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"

#include "OdysseyAnimationCookFormat.h"
#include "OdysseyAnimationCookFormatResolver.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageCompressor.h"
#include "OdysseyAnimationImageState.h"
#include "OdysseyAnimationLog.h"
#include "OdysseyAnimationRunTable.h"

TUniquePtr<FOdysseyAnimationCookedImages>
FOdysseyAnimationCooker::Cook(
    const FStringView OwnerName,
    const TConstArrayView<FOdysseyAnimationImage> Images,
    const FOdysseyAnimationRunTable& RunTable,
    const FOdysseyAnimationCookFormatResolver& FormatResolver,
    const TNotNull<const ITargetPlatform*> Platform)
{
    // Resolved before the images are looked at: a platform that takes no image cooks any animation.
    TOptional<FOdysseyAnimationCookFormat> Format = FormatResolver.Resolve(OwnerName, Platform, EOdysseyAnimationCookAlpha::Dropped);
    if (!Format.IsSet() || !Format->HasImages())
    {
        // Without a format the resolver logged the error; a platform that takes no image is not one.
        return MakeUnique<FOdysseyAnimationCookedImages>();
    }

    if (!CanCook(OwnerName, Images, RunTable))
    {
        return MakeUnique<FOdysseyAnimationCookedImages>();
    }

    const EOdysseyAnimationCookAlpha Alpha = FindAlpha(Images);
    if (Alpha == EOdysseyAnimationCookAlpha::Kept)
    {
        Format = FormatResolver.Resolve(OwnerName, Platform, EOdysseyAnimationCookAlpha::Kept);
        if (!Format.IsSet())
        {
            return MakeUnique<FOdysseyAnimationCookedImages>();
        }
    }

    TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Build(OwnerName, Images, *Format);
    if (!CookedImages.IsValid())
    {
        return MakeUnique<FOdysseyAnimationCookedImages>();
    }
    return CookedImages;
}

EOdysseyAnimationCookAlpha
FOdysseyAnimationCooker::FindAlpha(const TConstArrayView<FOdysseyAnimationImage> Images)
{
    for (const FOdysseyAnimationImage& Image : Images)
    {
        if (Image.HasAlpha())
        {
            return EOdysseyAnimationCookAlpha::Kept;
        }
    }
    return EOdysseyAnimationCookAlpha::Dropped;
}

TUniquePtr<FOdysseyAnimationCookedImages>
FOdysseyAnimationCooker::Build(const FStringView OwnerName, const TConstArrayView<FOdysseyAnimationImage> Images, const FOdysseyAnimationCookFormat& Format)
{
    const int32 NumImages = Images.Num();
    TArray<FIntPoint> Extents;
    Extents.Reserve(NumImages);
    for (const FOdysseyAnimationImage& Image : Images)
    {
        const FIntPoint Size = Image.GetSize();
        const FIntPoint Extent = FOdysseyAnimationImageCompressor::GetBlockAlignedExtent(Size, Format.PixelFormat);
        Extents.Add(Extent);
    }

    // Compressing is synchronous: this line tells a long cook is not stuck.
    const TCHAR* const FormatName = GetPixelFormatString(Format.PixelFormat);
    UE_LOGF(LogOdysseyAnimation, Display, "%.*ls: compressing %d images to %ls.", OwnerName.Len(), OwnerName.GetData(), NumImages, FormatName);

    TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = MakeUnique<FOdysseyAnimationCookedImages>(Format.PixelFormat, Extents);
    for (int32 ImageIndex = 0; ImageIndex < NumImages; ImageIndex++)
    {
        TStringBuilder<256> DebugName;
        DebugName << OwnerName << TEXT(" image ") << ImageIndex;
        const FStringView DebugNameView = DebugName.ToView();
        const FSharedBuffer Block = FOdysseyAnimationImageCompressor::Compress(Images[ImageIndex], Format, DebugNameView);
        if (Block.IsNull())
        {
            return nullptr;
        }

        const FMemoryView BlockView = Block.GetView();
        CookedImages->WriteBlock(ImageIndex, BlockView);
    }
    return CookedImages;
}

EOdysseyAnimationSavedImagesStatus
FOdysseyAnimationCooker::FindSavedImagesStatus(const TConstArrayView<FOdysseyAnimationImage> Images, const FOdysseyAnimationRunTable& RunTable)
{
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    for (const FOdysseyAnimationRun& Run : Runs)
    {
        if (Run.Exposure > 0 && !Images.IsValidIndex(Run.ImageIndex))
        {
            return EOdysseyAnimationSavedImagesStatus::MissingImage;
        }
    }

    for (const FOdysseyAnimationImage& Image : Images)
    {
        if (Image.GetState() != EOdysseyAnimationImageState::UpToDate)
        {
            return EOdysseyAnimationSavedImagesStatus::StaleImage;
        }
    }
    return EOdysseyAnimationSavedImagesStatus::UpToDate;
}

bool
FOdysseyAnimationCooker::CanCook(const FStringView OwnerName, const TConstArrayView<FOdysseyAnimationImage> Images, const FOdysseyAnimationRunTable& RunTable)
{
    const EOdysseyAnimationSavedImagesStatus Status = FindSavedImagesStatus(Images, RunTable);
    switch (Status)
    {
        case EOdysseyAnimationSavedImagesStatus::UpToDate:
            return true;

        case EOdysseyAnimationSavedImagesStatus::MissingImage:
            UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be cooked: some of its frames have no saved image. Open and save it in the editor.", OwnerName.Len(), OwnerName.GetData());
            return false;

        case EOdysseyAnimationSavedImagesStatus::StaleImage:
            UE_LOGF(LogOdysseyAnimation, Error, "%.*ls cannot be cooked: its saved images do not show its content. Open and save it in the editor.", OwnerName.Len(), OwnerName.GetData());
            return false;
    }
    checkNoEntry();
    return false;
}
#endif
