// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "OdysseyPainterEditorGuideSegment.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

class UOdysseyPainterEditorGuide;
class UOdysseyPainterEditorGuideFolder;
class UOdysseyPainterEditorGuideTree;
class UOdysseyPainterEditorLineGuide;

namespace Odyssey
{
namespace Guides
{
namespace Tests
{

static constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Distance in pixels or normalized units under which two positions are considered equal. */
static constexpr double PositionTolerance = 1.e-6;

/** Creates an empty guide tree in the transient package. */
UOdysseyPainterEditorGuideTree* CreateTree();

/** Creates a line guide named InName beneath InTree and appends it to InFolder, or to the root for a null folder. */
UOdysseyPainterEditorLineGuide* AddLine(UOdysseyPainterEditorGuideTree& InTree, UOdysseyPainterEditorGuideFolder* InFolder, const TCHAR* InName);

/** Creates a folder named InName beneath InTree and appends it to InFolder, or to the root for a null folder. */
UOdysseyPainterEditorGuideFolder* AddFolder(UOdysseyPainterEditorGuideTree& InTree, UOdysseyPainterEditorGuideFolder* InFolder, const TCHAR* InName);

/**
 * Describes the tree in display order, with names separated by commas and the content of a folder in brackets after its name.
 * For example, "A,F[B,C],D" has a root folder F holding B and C between A and D.
 */
FString DescribeTree(const UOdysseyPainterEditorGuideTree& InTree);

/** Joins the names of InGuides with commas, in their order. */
FString DescribeGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);

/** Reports an error unless InActual equals InExpected within PositionTolerance. */
void TestPosition(FAutomationTestBase& InTest, const TCHAR* InWhat, FVector2D InActual, FVector2D InExpected);

/**
 * Reports an error unless InActual holds the segments of InExpected, within PositionTolerance.
 * The order of the segments and the direction of each one are ignored: a guide line has no direction.
 */
void TestSegments(FAutomationTestBase& InTest, const TCHAR* InWhat, TConstArrayView<FOdysseyPainterEditorGuideSegment> InActual, TConstArrayView<FOdysseyPainterEditorGuideSegment> InExpected);

/** Reports an error unless InActual holds the positions of InExpected, in any order, within PositionTolerance. */
void TestPositions(FAutomationTestBase& InTest, const TCHAR* InWhat, TConstArrayView<FVector2D> InActual, TConstArrayView<FVector2D> InExpected);

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
