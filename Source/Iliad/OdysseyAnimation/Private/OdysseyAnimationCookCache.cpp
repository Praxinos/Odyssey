// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCookCache.h"

#if WITH_EDITOR
void
FOdysseyAnimationCookCache::Cache(const ITargetPlatform* Platform, TUniquePtr<FOdysseyAnimationCookedImages> CookedImages)
{
    check(CookedImages.IsValid());
    CookedImagesPerPlatform.Add(Platform, MoveTemp(CookedImages));
}

FOdysseyAnimationCookedImages*
FOdysseyAnimationCookCache::Find(const ITargetPlatform* Platform) const
{
    const TUniquePtr<FOdysseyAnimationCookedImages>* const CookedImages = CookedImagesPerPlatform.Find(Platform);
    if (CookedImages == nullptr)
    {
        return nullptr;
    }
    return CookedImages->Get();
}

void
FOdysseyAnimationCookCache::Release(const ITargetPlatform* Platform)
{
    CookedImagesPerPlatform.Remove(Platform);
}

void
FOdysseyAnimationCookCache::ReleaseAll()
{
    CookedImagesPerPlatform.Empty();
}
#endif
