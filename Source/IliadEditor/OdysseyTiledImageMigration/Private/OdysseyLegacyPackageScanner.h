// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class FAssetPackageData;
struct FAssetData;
struct FOdysseyLegacyContentRule;

/** A package whose content still uses a legacy form. */
struct FOdysseyLegacyPackage
{
    /** The long package name, e.g. /Game/Folder/Asset. */
    FName PackageName;

    /** The size of the package file, in bytes. */
    int64 DiskSize = 0;
};

namespace Odyssey::TiledImageMigration
{
/** Returns true when the package holds an object of one of the owner classes of the rule, under its current class name or a redirected one. */
bool HoldsOwners(const FAssetPackageData& PackageData, const FOdysseyLegacyContentRule& Rule);

/**
 * Returns true when a package needs a conversion: for one of the rules, it holds owners, see HoldsOwners(), and
 * none of its assets has the tag of the rule with its value.
 * @param PackageData What the asset registry knows of the saved package.
 * @param PackageAssets The assets saved in the package.
 * @param Rules The rules of the conversion, see GetLegacyContentRules(); 32 at most.
 */
bool HoldsLegacyContent(const FAssetPackageData& PackageData, TConstArrayView<FAssetData> PackageAssets, TConstArrayView<FOdysseyLegacyContentRule> Rules);

/**
 * Returns true when the package needs a conversion, as HoldsLegacyContent() defines it for what the asset registry
 * knows of the saved package. Returns false when the asset registry does not know the package.
 * Game thread.
 * @param Rules The rules of the conversion; 32 at most.
 */
bool IsLegacyPackage(FName PackageName, TConstArrayView<FOdysseyLegacyContentRule> Rules);

/**
 * Returns the packages of the asset registry that need a conversion, without loading them, as IsLegacyPackage() defines it.
 * Sorted by package name. Only reflects what the asset registry has gathered: call it once its initial scan is complete.
 * Game thread.
 * @param Rules The rules of the conversion; 32 at most.
 */
TArray<FOdysseyLegacyPackage> FindLegacyPackages(TConstArrayView<FOdysseyLegacyContentRule> Rules);
}
