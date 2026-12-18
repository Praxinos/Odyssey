// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorRasterSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::RasterSelectionCoreTests
{
using namespace Odyssey::PainterEditorTests::Selection;

/** Expected mask of the inverted polygon: every pixel but those of PolygonRect is selected. */
bool SelectsAllButPolygon(FIntPoint Position)
{
    return !PolygonRect.Contains(Position);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionNewSelectionIsEmptyTest, "Odyssey.PainterEditor.RasterSelection.NewSelectionIsEmpty", Odyssey::PainterEditorTests::TestFlags)
/** A selection that has just been initialized has a mask of the canvas size that selects no pixel. */
bool FOdysseyRasterSelectionNewSelectionIsEmptyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionCoreTests;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), Mask.IsValid()))
    {
        return false;
    }
    TestTrue(TEXT("A new selection is empty"), Selection->IsEmpty());
    const int32 WrongPixels = CountWrongMaskPixels(*this, *Mask, &SelectsNothing);
    TestEqual(TEXT("The mask of a new selection selects no pixel"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionAddSelectsPolygonTest, "Odyssey.PainterEditor.RasterSelection.AddSelectsPolygon", Odyssey::PainterEditorTests::TestFlags)
/** Adding a polygon selects the pixels that the polygon covers, and no other pixel. */
bool FOdysseyRasterSelectionAddSelectsPolygonTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionCoreTests;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakePolygonSelection();
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), Mask.IsValid()))
    {
        return false;
    }
    TestFalse(TEXT("The selection holds the polygon"), Selection->IsEmpty());
    const int32 WrongPixels = CountWrongMaskPixels(*this, *Mask, &SelectsPolygon);
    TestEqual(TEXT("The pixels inside the polygon are selected, the others are not"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionAddNotifiesOnceTest, "Odyssey.PainterEditor.RasterSelection.AddNotifiesOnce", Odyssey::PainterEditorTests::TestFlags)
/** Adding a polygon notifies the change of the selection exactly once. */
bool FOdysseyRasterSelectionAddNotifiesOnceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionCoreTests;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    // Listens after the initialization, which notifies too.
    int32 Notifications = 0;
    FSimpleMulticastDelegate& OnChanged = Selection->OnChanged();
    OnChanged.AddLambda([&Notifications]() -> void
    {
        ++Notifications;
    });
    Selection->Add(MakePolygon());
    TestEqual(TEXT("Add notifies the change once"), Notifications, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionInvertSwapsSelectionTest, "Odyssey.PainterEditor.RasterSelection.InvertSwapsSelection", Odyssey::PainterEditorTests::TestFlags)
/** Inverting a selection deselects its pixels and selects every other pixel of the canvas. */
bool FOdysseyRasterSelectionInvertSwapsSelectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionCoreTests;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakePolygonSelection();
    Selection->Invert();
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), Mask.IsValid()))
    {
        return false;
    }
    const int32 WrongPixels = CountWrongMaskPixels(*this, *Mask, &SelectsAllButPolygon);
    TestEqual(TEXT("Inverting deselects the polygon and selects the rest"), WrongPixels, 0);
    return true;
}

#endif
