// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class FAssetRegistryTagsContext;

/**
 * Adds the tag of each rule of the conversion, see Odyssey::TiledImageMigration::GetLegacyContentRules(), to every
 * saved asset whose package holds owners of the rule that are all converted.
 */
class FOdysseyLegacyContentTagWriter
{
public:
    /** Starts adding the tags to the saved assets. */
    void Start();

    /** Stops adding the tags. */
    void Stop();

private:
    /** Handler of OnGetExtraObjectTagsWithContext: adds the tags to the saved asset of Context. */
    static void AddTags(FAssetRegistryTagsContext Context);

private:
    /** The subscription to the extra tags of saved assets. */
    FDelegateHandle ExtraTagsHandle;
};
