// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTextureImportLayerStackResetter.h"

#include "Editor.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Subsystems/ImportSubsystem.h"

#include "OdysseyTextureLayerStackUserData.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTextureImport, Log, All);

namespace UE::OdysseyTexture::Private
{
    UImportSubsystem*
    FindImportSubsystem()
    {
        if (!GEditor)
        {
            return nullptr;
        }

        return GEditor->GetEditorSubsystem<UImportSubsystem>();
    }

    UAssetEditorSubsystem*
    FindAssetEditorSubsystem()
    {
        if (!GEditor)
        {
            return nullptr;
        }

        return GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
    }
}

FOdysseyTextureImportLayerStackResetter::FOdysseyTextureImportLayerStackResetter()
{
    UImportSubsystem* importSubsystem = UE::OdysseyTexture::Private::FindImportSubsystem();
    if (!importSubsystem)
    {
        UE_LOGF(LogOdysseyTextureImport, Warning, "Import subsystem unavailable: imported textures will keep their previous layer stack");
        return;
    }

    // OnAssetPostImport also fires on reimport, for Interchange and legacy factories alike
    mPostImportHandle = importSubsystem->OnAssetPostImport.AddRaw(this, &FOdysseyTextureImportLayerStackResetter::OnAssetPostImport);
}

FOdysseyTextureImportLayerStackResetter::~FOdysseyTextureImportLayerStackResetter()
{
    UImportSubsystem* importSubsystem = UE::OdysseyTexture::Private::FindImportSubsystem();
    if (!importSubsystem)
    {
        return;
    }

    importSubsystem->OnAssetPostImport.Remove(mPostImportHandle);
}

void
FOdysseyTextureImportLayerStackResetter::OnAssetPostImport(UFactory* iFactory, UObject* iObject) const
{
    ResetLayerStack(iObject);
}

void
FOdysseyTextureImportLayerStackResetter::ResetLayerStack(UObject* iObject) const
{
    UTexture2D* texture = Cast<UTexture2D>(iObject);
    if (!texture)
    {
        return;
    }

    UOdysseyTextureLayerStackUserData* userData = texture->GetAssetUserData<UOdysseyTextureLayerStackUserData>();
    if (!userData)
    {
        return;
    }

    UAssetEditorSubsystem* assetEditorSubsystem = UE::OdysseyTexture::Private::FindAssetEditorSubsystem();
    if (!assetEditorSubsystem)
    {
        UE_LOGF(LogOdysseyTextureImport, Warning, "Asset editor subsystem unavailable: layer stack of %ls not reset", *texture->GetPathName());
        return;
    }

    const TArray<IAssetEditorInstance*> openEditors = assetEditorSubsystem->FindEditorsForAsset(texture);
    if (openEditors.Num() > 0)
    {
        ResetLayerStackOfEditedTexture(texture, userData, assetEditorSubsystem);
        return;
    }

    userData->ResetLayerStack();
}

void
FOdysseyTextureImportLayerStackResetter::ResetLayerStackOfEditedTexture(TNotNull<UTexture2D*> iTexture, TNotNull<UOdysseyTextureLayerStackUserData*> iUserData, TNotNull<UAssetEditorSubsystem*> iAssetEditorSubsystem) const
{
    // Closing the editor writes its old layer stack back into the texture source: keep the imported image to restore it
    FImage importedImage;
    const bool bHasImportedImage = iTexture->Source.GetMipImage(importedImage, 0);
    iAssetEditorSubsystem->CloseAllEditorsForAsset(iTexture);

    if (bHasImportedImage)
    {
        // PreEditChange waits for the build the editor closing started
        iTexture->PreEditChange(nullptr);
        iTexture->Source.Init(importedImage);
        iTexture->PostEditChange();
    }
    else
    {
        UE_LOGF(LogOdysseyTextureImport, Warning, "Could not read the imported image of %ls: its editor may have written the previous layer stack back", *iTexture->GetPathName());
    }

    iUserData->ResetLayerStack();
    iAssetEditorSubsystem->OpenEditorForAsset(iTexture);
}
