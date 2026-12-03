// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/ObjectMacros.h"

#include "ArianeEditorProjectSettings.generated.h"


/**
 * Implements the Editor's project settings, shared by the whole team through the project's config.
 * Empty for now: user preferences go to UArianeEditorUserSettings.
 */
UCLASS(config=Ariane, defaultconfig)
class ARIANEEDITOR_API UArianeEditorProjectSettings : public UObject
{
    GENERATED_UCLASS_BODY()

public:
    static UArianeEditorProjectSettings* Get();
};
