// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTextureHelper.h"

#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Engine/Texture2D.h"
#include "UObject/LinkerLoad.h"
#include "UObject/Package.h"

namespace Odyssey::TextureHelper
{
void
ReleaseLegacyTexture(const TNotNull<UTexture2D*> Texture)
{
    // The texture may not be post-loaded yet: its PostLoad() would then build it from the source freed below.
    Texture->ConditionalPostLoad();
    // The build started at load would otherwise take memory and delay the load of the next objects.
    UObject* const Objects[] = { Texture };
    FAssetCompilingManager& CompilingManager = FAssetCompilingManager::Get();
    CompilingManager.MarkCompilationAsCanceled(Objects);
    // A canceled build may still read the source freed below; waiting on its task creates no resource from its empty data.
    Texture->BlockOnAnyAsyncBuild();

    // The canceled build's stand-in resource would otherwise report a compilation that blocks unloading the package.
    Texture->ReleaseResource();
    // Saving the package over its file would otherwise load this source back.
    Texture->Source.Reset();
    // Otherwise the next load of a package importing it recreates the texture from its export, source and build included.
    FLinkerLoad::InvalidateExport(Texture);
    // Out of the package, which saves and unloads every object it holds, garbage included, until the garbage collector runs.
    UPackage* const TransientPackage = GetTransientPackage();
    Texture->Rename(nullptr, TransientPackage, REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
    Texture->ClearFlags(RF_Standalone | RF_Public);
    Texture->MarkAsGarbage();
}
}
#endif
