// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019
#pragma once

#include "Modules/ModuleManager.h"
#include "Templates/UniquePtr.h"

class FOdysseyTextureImportLayerStackResetter;

class FOdysseyTextureModule
    : public IModuleInterface
{
public:
    // IModuleInterface interface
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;

private:
    void CreateImportLayerStackResetter();

private:
    /** Resets layer stacks of imported textures; created after engine init, destroyed on module shutdown. */
    TUniquePtr<FOdysseyTextureImportLayerStackResetter> mImportLayerStackResetter;
};
