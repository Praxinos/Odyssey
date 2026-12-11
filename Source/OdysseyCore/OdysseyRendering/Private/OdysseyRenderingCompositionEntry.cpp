// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyRenderingCompositionEntry.h"

#include "Algo/AnyOf.h"
#include "Algo/Transform.h"

FOdysseyRenderingCompositionEntry::FOdysseyRenderingCompositionEntry(FGuid InId, uint64 InRevision)
    : Id(InId)
    , Revision(InRevision)
{
}

TArray<FGuid>
UE::OdysseyRendering::GetRenderingIds(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition)
{
    TArray<FGuid> Ids;
    Ids.Reserve(Composition.Num());
    Algo::Transform(Composition, Ids, &FOdysseyRenderingCompositionEntry::Id);
    return Ids;
}

bool
UE::OdysseyRendering::ContainsRenderingId(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition, FGuid Id)
{
    return Algo::AnyOf(Composition, [&Id](const FOdysseyRenderingCompositionEntry& Entry) -> bool
    {
        return Entry.Id == Id;
    });
}

TArray<FOdysseyRenderingCompositionEntry>
UE::OdysseyRendering::MakeUnrevisedComposition(TConstArrayView<FGuid> Ids)
{
    TArray<FOdysseyRenderingCompositionEntry> Composition;
    Composition.Reserve(Ids.Num());
    for (const FGuid& Id : Ids)
    {
        Composition.Emplace(Id, 0);
    }
    return Composition;
}
