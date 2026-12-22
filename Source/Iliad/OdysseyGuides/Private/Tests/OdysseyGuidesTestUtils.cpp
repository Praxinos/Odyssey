// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyGuidesTestUtils.h"

#include "UObject/Package.h"

#include "OdysseyPainterEditorGuideFolder.h"
#include "OdysseyPainterEditorGuideTree.h"
#include "Shapes/OdysseyPainterEditorLineGuide.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace Guides
{
namespace Tests
{

namespace
{

/** Returns the name of InGuide, or "null" for a missing guide. */
FString GetGuideName(const UOdysseyPainterEditorGuide* InGuide)
{
    if (!InGuide)
        return TEXT("null");
    return InGuide->Name.ToString();
}

/** Appends the description of InGuides to OutDescription, as DescribeTree does. */
void DescribeGuideArray(TConstArrayView<TObjectPtr<UOdysseyPainterEditorGuide>> InGuides, FString& OutDescription)
{
    for (int32 Index = 0; Index < InGuides.Num(); ++Index)
    {
        const UOdysseyPainterEditorGuide* Guide = InGuides[Index];
        if (Index > 0)
            OutDescription += TEXT(",");
        OutDescription += GetGuideName(Guide);

        if (const UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(Guide))
        {
            OutDescription += TEXT("[");
            DescribeGuideArray(Folder->Children, OutDescription);
            OutDescription += TEXT("]");
        }
    }
}

/** Adds InGuide to InFolder, or to the root of InTree for a null folder. */
void AppendGuide(UOdysseyPainterEditorGuideTree& InTree, UOdysseyPainterEditorGuideFolder* InFolder, UOdysseyPainterEditorGuide& InGuide, const TCHAR* InName)
{
    InGuide.Name = FText::FromString(InName);
    InTree.GetChildren(InFolder).Add(&InGuide);
}

/** Whether InA and InB join the same two positions, in either direction. */
bool IsSameSegment(const FOdysseyPainterEditorGuideSegment& InA, const FOdysseyPainterEditorGuideSegment& InB)
{
    const bool bSameDirection = InA.Start.Equals(InB.Start, PositionTolerance) && InA.End.Equals(InB.End, PositionTolerance);
    const bool bOppositeDirection = InA.Start.Equals(InB.End, PositionTolerance) && InA.End.Equals(InB.Start, PositionTolerance);
    return bSameDirection || bOppositeDirection;
}

} // namespace

UOdysseyPainterEditorGuideTree* CreateTree()
{
    return NewObject<UOdysseyPainterEditorGuideTree>(GetTransientPackage());
}

UOdysseyPainterEditorLineGuide* AddLine(UOdysseyPainterEditorGuideTree& InTree, UOdysseyPainterEditorGuideFolder* InFolder, const TCHAR* InName)
{
    UOdysseyPainterEditorLineGuide* Line = NewObject<UOdysseyPainterEditorLineGuide>(&InTree);
    AppendGuide(InTree, InFolder, *Line, InName);
    return Line;
}

UOdysseyPainterEditorGuideFolder* AddFolder(UOdysseyPainterEditorGuideTree& InTree, UOdysseyPainterEditorGuideFolder* InFolder, const TCHAR* InName)
{
    UOdysseyPainterEditorGuideFolder* Folder = NewObject<UOdysseyPainterEditorGuideFolder>(&InTree);
    AppendGuide(InTree, InFolder, *Folder, InName);
    return Folder;
}

FString DescribeTree(const UOdysseyPainterEditorGuideTree& InTree)
{
    FString Description;
    DescribeGuideArray(InTree.Guides, Description);
    return Description;
}

FString DescribeGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides)
{
    TArray<FString> Names;
    Names.Reserve(InGuides.Num());
    for (const UOdysseyPainterEditorGuide* Guide : InGuides)
        Names.Add(GetGuideName(Guide));
    return FString::Join(Names, TEXT(","));
}

void TestPosition(FAutomationTestBase& InTest, const TCHAR* InWhat, FVector2D InActual, FVector2D InExpected)
{
    if (!InActual.Equals(InExpected, PositionTolerance))
        InTest.AddError(FString::Printf(TEXT("%s: expected %s, got %s."), InWhat, *InExpected.ToString(), *InActual.ToString()));
}

void TestSegments(FAutomationTestBase& InTest, const TCHAR* InWhat, TConstArrayView<FOdysseyPainterEditorGuideSegment> InActual, TConstArrayView<FOdysseyPainterEditorGuideSegment> InExpected)
{
    InTest.TestEqual(FString::Printf(TEXT("%s: segment count"), InWhat), InActual.Num(), InExpected.Num());

    // Each expected segment consumes one matching actual segment, so duplicates must match in number too.
    TArray<FOdysseyPainterEditorGuideSegment> Remaining(InActual);
    for (const FOdysseyPainterEditorGuideSegment& Expected : InExpected)
    {
        const int32 Index = Remaining.IndexOfByPredicate([&Expected](const FOdysseyPainterEditorGuideSegment& InSegment) -> bool { return IsSameSegment(InSegment, Expected); });
        if (Index == INDEX_NONE)
            InTest.AddError(FString::Printf(TEXT("%s: missing segment %s - %s."), InWhat, *Expected.Start.ToString(), *Expected.End.ToString()));
        else
            Remaining.RemoveAtSwap(Index);
    }
}

void TestPositions(FAutomationTestBase& InTest, const TCHAR* InWhat, TConstArrayView<FVector2D> InActual, TConstArrayView<FVector2D> InExpected)
{
    InTest.TestEqual(FString::Printf(TEXT("%s: position count"), InWhat), InActual.Num(), InExpected.Num());

    TArray<FVector2D> Remaining(InActual);
    for (const FVector2D& Expected : InExpected)
    {
        const int32 Index = Remaining.IndexOfByPredicate([Expected](FVector2D InPosition) -> bool { return InPosition.Equals(Expected, PositionTolerance); });
        if (Index == INDEX_NONE)
            InTest.AddError(FString::Printf(TEXT("%s: missing position %s."), InWhat, *Expected.ToString()));
        else
            Remaining.RemoveAtSwap(Index);
    }
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
