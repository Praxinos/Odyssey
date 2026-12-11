// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyLegacyContentTagWriter.h"

#include "UObject/AssetRegistryTagsContext.h"
#include "UObject/Package.h"
#include "UObject/UObjectHash.h"

#include "OdysseyLegacyContentRule.h"

namespace UE::OdysseyTiledImageMigration::Private
{
/** Returns true when the object is of one of the owner classes of the rule. */
bool IsOwner(const UObject& Object, const FOdysseyLegacyContentRule& Rule)
{
    for (const UClass* OwnerClass : Rule.OwnerClasses)
    {
        if (Object.IsA(OwnerClass))
        {
            return true;
        }
    }
    return false;
}

/** Returns true when the package holds owners of the rule, and all of them are converted. */
bool HoldsOnlyConvertedOwners(TNotNull<const UPackage*> Package, const FOdysseyLegacyContentRule& Rule)
{
    bool bHoldsOwner = false;
    bool bHoldsLegacyOwner = false;
    // A save writes neither transient nor garbage objects, and calls no PreSave on them.
    ForEachObjectWithPackage(Package, [&bHoldsOwner, &bHoldsLegacyOwner, &Rule](UObject* Object) -> bool
    {
        if (!IsOwner(*Object, Rule))
        {
            // Keeps iterating.
            return true;
        }

        bHoldsOwner = true;
        bHoldsLegacyOwner = !Rule.IsConverted(*Object);
        // Stops at the first owner that is not converted.
        return !bHoldsLegacyOwner;
    }, EGetObjectsFlags::IncludeNestedObjects, RF_Transient, EInternalObjectFlags::Garbage);
    return bHoldsOwner && !bHoldsLegacyOwner;
}
}

void
FOdysseyLegacyContentTagWriter::Start()
{
    const UObject::FAssetRegistryTag::FOnGetObjectAssetRegistryTagsWithContext::FDelegate Delegate =
        UObject::FAssetRegistryTag::FOnGetObjectAssetRegistryTagsWithContext::FDelegate::CreateStatic(&FOdysseyLegacyContentTagWriter::AddTags);
    ExtraTagsHandle = UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.Add(Delegate);
}

void
FOdysseyLegacyContentTagWriter::Stop()
{
    UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.Remove(ExtraTagsHandle);
    ExtraTagsHandle.Reset();
}

//static
// Runs on any thread: the engine may gather the tags on a background thread during a concurrent save.
void
FOdysseyLegacyContentTagWriter::AddTags(FAssetRegistryTagsContext Context)
{
    using namespace UE::OdysseyTiledImageMigration::Private;
    // The tags only matter in the saved package, which the asset registry reads without loading it.
    if (!Context.IsSaving())
    {
        return;
    }

    const UObject* Asset = Context.GetObject();
    const UPackage* Package = Asset->GetPackage();
    const TArray<FOdysseyLegacyContentRule> Rules = Odyssey::TiledImageMigration::GetLegacyContentRules();
    for (const FOdysseyLegacyContentRule& Rule : Rules)
    {
        if (!HoldsOnlyConvertedOwners(Package, Rule))
        {
            continue;
        }

        UObject::FAssetRegistryTag Tag(Rule.ConvertedTag, Rule.ConvertedValue, UObject::FAssetRegistryTag::TT_Hidden);
        Context.AddTag(MoveTemp(Tag));
    }
}
