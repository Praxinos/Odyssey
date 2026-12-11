// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyLegacyPackageScanner.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "UObject/CoreRedirects.h"

#include "OdysseyLegacyContentRule.h"
#include "OdysseyTiledImageMigrationLog.h"

namespace UE::OdysseyTiledImageMigration::Private
{
/** A set of rules: bit N stands for the rule of index N. */
using FRuleSet = uint32;

/** A package holding owners of some rules. */
struct FOwnerPackage
{
    /** The package, with the size of its file. */
    FOdysseyLegacyPackage Package;

    /** The rules whose owners the package holds. */
    FRuleSet HeldRules = 0;
};

/** Returns true when the imported class, as named in the package file, is one of the owner classes once redirected. */
bool IsOwnerClass(FName ImportedClass, TConstArrayView<const UClass*> OwnerClasses)
{
    // The registry keeps the class names as saved: older assets name the classes before their redirects.
    const FString ImportedClassName = ImportedClass.ToString();
    const FCoreRedirectObjectName SavedName(ImportedClassName);
    const FCoreRedirectObjectName CurrentName = FCoreRedirects::GetRedirectedName(ECoreRedirectFlags::Type_Class, SavedName);
    const FTopLevelAssetPath CurrentPath(CurrentName.PackageName, CurrentName.ObjectName);
    for (const UClass* OwnerClass : OwnerClasses)
    {
        if (OwnerClass->GetClassPathName() == CurrentPath)
        {
            return true;
        }
    }
    return false;
}

/** Returns the rules that have the imported class among their owner classes. */
FRuleSet FindRulesOwning(FName ImportedClass, TConstArrayView<FOdysseyLegacyContentRule> Rules)
{
    FRuleSet OwningRules = 0;
    for (int32 RuleIndex = 0; RuleIndex < Rules.Num(); RuleIndex++)
    {
        if (IsOwnerClass(ImportedClass, Rules[RuleIndex].OwnerClasses))
        {
            OwningRules |= FRuleSet(1) << RuleIndex;
        }
    }
    return OwningRules;
}

/**
 * Returns the rules whose owners the package holds, as HoldsOwners() defines it.
 * @param InOutOwningRulesCache The rules owning each imported class name already met: most packages share the same
 *                              few classes, whose redirects are then resolved once.
 */
FRuleSet FindHeldRules(const FAssetPackageData& PackageData, TConstArrayView<FOdysseyLegacyContentRule> Rules, TMap<FName, FRuleSet>& InOutOwningRulesCache)
{
    FRuleSet HeldRules = 0;
    for (const FName ImportedClass : PackageData.ImportedClasses)
    {
        const FRuleSet* const CachedRules = InOutOwningRulesCache.Find(ImportedClass);
        if (CachedRules)
        {
            HeldRules |= *CachedRules;
            continue;
        }

        const FRuleSet OwningRules = FindRulesOwning(ImportedClass, Rules);
        InOutOwningRulesCache.Add(ImportedClass, OwningRules);
        HeldRules |= OwningRules;
    }
    return HeldRules;
}

/** Returns true when, for one of the held rules, none of the assets of the package has the tag of the rule with its value. */
bool LacksTagOfHeldRule(TConstArrayView<FAssetData> PackageAssets, TConstArrayView<FOdysseyLegacyContentRule> Rules, FRuleSet HeldRules)
{
    for (int32 RuleIndex = 0; RuleIndex < Rules.Num(); RuleIndex++)
    {
        const FOdysseyLegacyContentRule& Rule = Rules[RuleIndex];
        const bool bHeld = (HeldRules & (FRuleSet(1) << RuleIndex)) != 0;
        if (bHeld && !Odyssey::TiledImageMigration::HasTagValue(PackageAssets, Rule.ConvertedTag, Rule.ConvertedValue))
        {
            return true;
        }
    }
    return false;
}

/** Returns the assets saved in a package, as the asset registry knows them. */
TArray<FAssetData> FindSavedAssets(const IAssetRegistry& Registry, FName PackageName)
{
    TArray<FAssetData> Assets;
    Registry.GetAssetsByPackageName(PackageName, Assets, /*bIncludeOnlyOnDiskAssets*/ true);
    return Assets;
}
}

namespace Odyssey::TiledImageMigration
{
bool HoldsOwners(const FAssetPackageData& PackageData, const FOdysseyLegacyContentRule& Rule)
{
    using namespace UE::OdysseyTiledImageMigration::Private;
    const TConstArrayView<FOdysseyLegacyContentRule> Rules = MakeArrayView(&Rule, 1);
    TMap<FName, FRuleSet> OwningRulesCache;
    return FindHeldRules(PackageData, Rules, OwningRulesCache) != 0;
}

bool HoldsLegacyContent(const FAssetPackageData& PackageData, TConstArrayView<FAssetData> PackageAssets, TConstArrayView<FOdysseyLegacyContentRule> Rules)
{
    using namespace UE::OdysseyTiledImageMigration::Private;
    check(Rules.Num() <= 32);
    TMap<FName, FRuleSet> OwningRulesCache;
    const FRuleSet HeldRules = FindHeldRules(PackageData, Rules, OwningRulesCache);
    return LacksTagOfHeldRule(PackageAssets, Rules, HeldRules);
}

bool IsLegacyPackage(FName PackageName, TConstArrayView<FOdysseyLegacyContentRule> Rules)
{
    using namespace UE::OdysseyTiledImageMigration::Private;
    check(IsInGameThread());
    const IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    const TOptional<FAssetPackageData> PackageData = Registry.GetAssetPackageDataCopy(PackageName);
    if (!PackageData)
    {
        UE_LOGF(LogOdysseyTiledImageMigration, Warning, "%ls is unknown to the asset registry.", *PackageName.ToString());
        return false;
    }

    const TArray<FAssetData> Assets = FindSavedAssets(Registry, PackageName);
    return HoldsLegacyContent(*PackageData, Assets, Rules);
}

TArray<FOdysseyLegacyPackage> FindLegacyPackages(TConstArrayView<FOdysseyLegacyContentRule> Rules)
{
    using namespace UE::OdysseyTiledImageMigration::Private;
    TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::TiledImageMigration::FindLegacyPackages);
    check(IsInGameThread());
    check(Rules.Num() <= 32);
    const IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    TArray<FOwnerPackage> OwnerPackages;
    TMap<FName, FRuleSet> OwningRulesCache;
    // Called within the registry lock, which forbids reading the tags of the assets: they are read once the enumeration ends.
    Registry.EnumerateAllPackages([&OwnerPackages, &OwningRulesCache, Rules](FName PackageName, const FAssetPackageData& PackageData) -> void
    {
        const FRuleSet HeldRules = FindHeldRules(PackageData, Rules, OwningRulesCache);
        if (HeldRules != 0)
        {
            OwnerPackages.Add({ { PackageName, PackageData.DiskSize }, HeldRules });
        }
    });

    TArray<FOdysseyLegacyPackage> Packages;
    Packages.Reserve(OwnerPackages.Num());
    for (const FOwnerPackage& OwnerPackage : OwnerPackages)
    {
        const TArray<FAssetData> Assets = FindSavedAssets(Registry, OwnerPackage.Package.PackageName);
        if (LacksTagOfHeldRule(Assets, Rules, OwnerPackage.HeldRules))
        {
            Packages.Add(OwnerPackage.Package);
        }
    }

    Packages.Sort([](const FOdysseyLegacyPackage& Left, const FOdysseyLegacyPackage& Right) -> bool
    {
        return Left.PackageName.LexicalLess(Right.PackageName);
    });
    return Packages;
}
}
