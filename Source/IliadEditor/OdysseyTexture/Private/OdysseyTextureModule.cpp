// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTextureModule.h"

#include "Misc/CoreDelegates.h"

#include "OdysseyTextureImportLayerStackResetter.h"

#define LOCTEXT_NAMESPACE "TextureEditor"

void
FOdysseyTextureModule::StartupModule()
{
    // GEditor, needed by the resetter, does not exist yet at this loading phase
    FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FOdysseyTextureModule::CreateImportLayerStackResetter);
}

void
FOdysseyTextureModule::ShutdownModule()
{
    FCoreDelegates::GetOnPostEngineInit().RemoveAll(this);
    mImportLayerStackResetter.Reset();
}

void
FOdysseyTextureModule::CreateImportLayerStackResetter()
{
    mImportLayerStackResetter = MakeUnique<FOdysseyTextureImportLayerStackResetter>();
}

IMPLEMENT_MODULE( FOdysseyTextureModule, OdysseyTexture );

#undef LOCTEXT_NAMESPACE
