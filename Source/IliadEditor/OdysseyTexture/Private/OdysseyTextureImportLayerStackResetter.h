// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019
#pragma once

#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"
#include "Misc/NotNull.h"

class UAssetEditorSubsystem;
class UFactory;
class UOdysseyTextureLayerStackUserData;
class UTexture2D;

/**
 * Resets the layer stack of every texture whose source an import replaces.
 *
 * Interchange imports over an existing texture by reusing the texture object: its source is replaced
 * but its asset user data is kept, so without this the old layer stack would be painted back into the texture.
 *
 * Needs GEditor: create it once the engine is initialized.
 */
class FOdysseyTextureImportLayerStackResetter
{
public:
    /** Starts resetting layer stacks on import; does nothing (and warns) if the editor import subsystem is unavailable. */
    FOdysseyTextureImportLayerStackResetter();

    /** Stops listening to imports. */
    ~FOdysseyTextureImportLayerStackResetter();

    FOdysseyTextureImportLayerStackResetter(const FOdysseyTextureImportLayerStackResetter&) = delete;
    FOdysseyTextureImportLayerStackResetter& operator=(const FOdysseyTextureImportLayerStackResetter&) = delete;

private:
    void OnAssetPostImport(UFactory* iFactory, UObject* iObject) const;

    /** Resets the layer stack of iObject if it is a texture carrying Odyssey layer stack user data, reopening its open editors; ignores any other object. */
    void ResetLayerStack(UObject* iObject) const;

    /** Resets the layer stack of iTexture while its editors are open: closes them, keeping the imported source, then reopens one on the new stack. */
    void ResetLayerStackOfEditedTexture(TNotNull<UTexture2D*> iTexture, TNotNull<UOdysseyTextureLayerStackUserData*> iUserData, TNotNull<UAssetEditorSubsystem*> iAssetEditorSubsystem) const;

private:
    /** Binding to UImportSubsystem::OnAssetPostImport, removed on destruction. */
    FDelegateHandle mPostImportHandle;
};
