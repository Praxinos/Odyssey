// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyCompositingColors.h"
#include "OdysseyLayer.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** Undoing and redoing the clear of a raster cell, and undoing the merge of raster layers, restore the frames of an animation. */
namespace Odyssey::AnimationEditorUndoTiledImageTests
{
using namespace Odyssey::AnimationEditorTests;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledClearUndoTest, "Odyssey.Animation.TiledImage.Clear.Undo", Odyssey::AnimationEditorTests::Flags)
/** Undoing the clear of a cell shows its pixels again, and redoing it empties the cell again. */
bool FOdysseyAnimationTiledClearUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoTiledImageTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        const TArray<FLinearColor> BeforeClear = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        UOdysseyAnimationCellImageRaster* FirstCell = Cell(Animation.Get(), 0);
        // Clear() opens its own transaction.
        FirstCell->Clear();
        const bool bUndone = GEditor->UndoTransaction();
        if (!TestTrue(Name + TEXT(": undo the clear"), bUndone))
        {
            continue;
        }

        const TArray<FLinearColor> AfterUndo = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        ComparePixels(*this, Name + TEXT(": the undone clear shows the cell pixels"), BeforeClear, AfterUndo, 0.0001f);
        const bool bRedone = GEditor->RedoTransaction();
        if (!TestTrue(Name + TEXT(": redo the clear"), bRedone))
        {
            continue;
        }

        const TArray<FLinearColor> AfterRedo = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the redone clear renders nothing"), AfterRedo, FLinearColor::Transparent, 0.0001f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationMergeUndoTest, "Odyssey.Animation.Merge.Undo", Odyssey::AnimationEditorTests::Flags)
/**
 * Undoing the merge of two raster layers restores both layers and the frames they showed,
 * in 8-bit and float animations, with encoded and linear compositing.
 */
bool FOdysseyAnimationMergeUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoTiledImageTests;
    Odyssey::AnimationEditorTests::FScopedTestTransactionBuffer TransactionBuffer;
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        for (const EOdysseyCompositingMode Mode : MergeCompositingModes)
        {
            const FString Name = MergeCaseName(Format, Mode);
            const FMergeFixture Fixture = MakeMergeFixture(Format, Mode);
            UOdysseyAnimation* const Animation = Fixture.Animation.Get();
            const TArray<TArray<FLinearColor>> Frames = RenderMergeFrames(Animation);
            const TArray<UOdysseyLayer*>& RootLayers = Fixture.Stack->GetRootLayers();
            const int32 LayerCount = RootLayers.Num();

            const UOdysseyLayer* Merged = nullptr;
            {
                FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationTiledImageTests", "Merge", "Merge layers"));
                Merged = Fixture.Stack->MergeLayers({ Fixture.Bottom, Fixture.Top });
            }
            if (!TestNotNull(Name + TEXT(": merge the layers"), Merged))
            {
                continue;
            }

            const bool bUndone = GEditor->UndoTransaction();
            TestTrue(Name + TEXT(": undo the merge"), bUndone);
            const TArray<UOdysseyLayer*>& RestoredRootLayers = Fixture.Stack->GetRootLayers();
            TestEqual(Name + TEXT(": undo restores the layers"), RestoredRootLayers.Num(), LayerCount);
            for (int32 Frame = 0; Frame < MergeFrameCount; ++Frame)
            {
                const FString What = FString::Printf(TEXT("%s: undone frame %d"), *Name, Frame);
                const TArray<FLinearColor> UndoneFrame = Render(Animation, Frame, EOdysseyRenderingType::Render);
                ComparePixels(*this, What, Frames[Frame], UndoneFrame, 0.0001f);
            }
        }
    }
    return true;
}

#endif
