// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorContent.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** A vector cell renders its scene into a tiled image, as a raster cell shows its pixels, and its layer has display options. */
namespace Odyssey::AnimationEditorCoreVectorTests
{
using Odyssey::AnimationEditorTests::CheckUniform;
using Odyssey::AnimationEditorTests::ComparePixels;
using Odyssey::AnimationEditorTests::FillUniform;
using Odyssey::AnimationEditorTests::FirstVectorCell;
using Odyssey::AnimationEditorTests::FormatName;
using Odyssey::AnimationEditorTests::Formats;
using Odyssey::AnimationEditorTests::MakeAnimation;
using Odyssey::AnimationEditorTests::MakePlayer;
using Odyssey::AnimationEditorTests::MakeVectorAnimation;
using Odyssey::AnimationEditorTests::Monochrome;
using Odyssey::AnimationEditorTests::ReadUpdatedPixels;
using Odyssey::AnimationEditorTests::Render;
using Odyssey::AnimationEditorTests::SetSceneColor;
using Odyssey::AnimationEditorTests::VectorFill;
using Odyssey::AnimationEditorTests::VectorLinear;
using Odyssey::AnimationEditorTests::VectorTolerance;

/** A color the edited scene of a duplicate fills the canvas with: not VectorFill, and asymmetric as it is. */
const FColor OtherFill(30, 180, 90, 255);

/** Returns the first cell of the first layer of an animation, whatever its class. */
UOdysseyAnimationCell* FirstCell(const UOdysseyAnimation* Animation)
{
    return CastChecked<UOdysseyAnimationLayer>(OdysseyAnimationEditor::GetLayerStack(Animation)->GetRootLayers()[0])->GetCells()[0];
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorRenderTest, "Odyssey.Animation.Vector.Render", Odyssey::AnimationEditorTests::Flags)

/**
 * A vector cell renders its scene into a tiled image of 8-bit or half float tiles when its animation is first displayed,
 * and shows it on each of its frames.
 */
bool FOdysseyAnimationVectorRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        const float Precision = VectorTolerance(Format);
        UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
        TestNull(Name + TEXT(": the scene is not rendered before it is displayed"), Cell->GetVectorContent().GetTiledImage());

        const FLinearColor Expected = VectorLinear(VectorFill, Format);
        const TArray<FLinearColor> Plain = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the animation shows the scene of its vector cell"), Plain, Expected, Precision);
        const TArray<FLinearColor> SecondFrame = Render(Animation.Get(), 1, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the cell is shown on its second frame"), SecondFrame, Expected, Precision);
        const UOdysseyTiledImage* Image = Cell->GetVectorContent().GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the render is held by a tiled image"), Image))
        {
            return false;
        }
        // A memory and precision decision the uniform colors above cannot see: float tiles would pass them at four times the memory.
        TestEqual(Name + TEXT(": the tiles hold the colors the animation renders"), Image->GetFormat(),
            Format == EOdysseyAnimationFormat::BGRA8 ? EOdysseyTiledImageFormat::RGBA16F : EOdysseyTiledImageFormat::RGBA8);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorOutOfPegsTest, "Odyssey.Animation.Vector.OutOfPegs", Odyssey::AnimationEditorTests::Flags)

/** A vector cell applies its out of pegs transform as a raster cell holding the same pixels does. */
bool FOdysseyAnimationVectorOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        const float Precision = VectorTolerance(Format);
        UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
        const TArray<FLinearColor> Plain = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);

        // A raster cell holding the same pixels is the reference of the out of pegs transform.
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
        UOdysseyAnimation* const NewRasterAnimation = MakeAnimation(TransientPackage, Format, RasterLayerClass, RasterCellClass);
        TStrongObjectPtr<UOdysseyAnimation> RasterAnimation(NewRasterAnimation);
        UOdysseyAnimationCell* const RasterFirstCell = FirstCell(RasterAnimation.Get());
        UOdysseyAnimationCellImageRaster* RasterCell = CastChecked<UOdysseyAnimationCellImageRaster>(RasterFirstCell);
        FillUniform(RasterCell, VectorFill);
        FOdysseyAnimationCellOutOfPegs Pegs;
        Pegs.Pan = FVector2D(7, -4);
        Pegs.Rotation = 17;
        Pegs.Scale = FVector2D(80, 80);
        Cell->SetOutOfPegs(Pegs);
        RasterCell->SetOutOfPegs(Pegs);
        const TArray<FLinearColor> Moved = Render(Animation.Get(), 0, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
        const TArray<FLinearColor> RasterMoved = Render(RasterAnimation.Get(), 0, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
        ComparePixels(*this, Name + TEXT(": the vector cell is moved out of pegs as a raster cell"), RasterMoved, Moved, Precision);
        TestFalse(Name + TEXT(": the out of pegs transform changes the render"), Moved == Plain);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDuplicateTest, "Odyssey.Animation.Vector.Duplicate", Odyssey::AnimationEditorTests::Flags)

/** A duplicated vector cell renders from its own scene into its own image: the edits of the duplicate do not change the original. */
bool FOdysseyAnimationVectorDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        const float Precision = VectorTolerance(Format);
        UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
        const TArray<FLinearColor> Plain = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        const FLinearColor Expected = VectorLinear(VectorFill, Format);
        CheckUniform(*this, Name + TEXT(": the original shows its scene"), Plain, Expected, Precision);
        const FOdysseyVectorContent& Content = Cell->GetVectorContent();
        const UOdysseyTiledImage* Image = Content.GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the original renders into a tiled image"), Image))
        {
            return false;
        }

        UOdysseyAnimation* const NewDuplicate = DuplicateObject<UOdysseyAnimation>(Animation.Get(), TransientPackage);
        TStrongObjectPtr<UOdysseyAnimation> Duplicate(NewDuplicate);
        UOdysseyAnimationCellImageVector* DuplicateCell = FirstVectorCell(Duplicate.Get());
        const FOdysseyVectorContent& DuplicateContent = DuplicateCell->GetVectorContent();
        TestNull(Name + TEXT(": the render is not duplicated"), DuplicateContent.GetTiledImage());
        TestTrue(Name + TEXT(": the duplicate has its own scene"), DuplicateCell->GetVectorCell() != Cell->GetVectorCell());
        CheckUniform(*this, Name + TEXT(": the duplicate shows the duplicated scene"), Render(Duplicate.Get(), 0, EOdysseyRenderingType::Render), VectorLinear(VectorFill, Format), Precision);
        const UOdysseyTiledImage* DuplicateImage = DuplicateContent.GetTiledImage();
        if (TestNotNull(Name + TEXT(": the duplicate renders into a tiled image"), DuplicateImage))
        {
            TestTrue(Name + TEXT(": the duplicate renders into its own image"), DuplicateImage != Image);
        }

        SetSceneColor(DuplicateCell, OtherFill);
        CheckUniform(*this, Name + TEXT(": the duplicate shows the edits of its scene"), Render(Duplicate.Get(), 0, EOdysseyRenderingType::Render), VectorLinear(OtherFill, Format), Precision);
        CheckUniform(*this, Name + TEXT(": the original is not changed by the edits of the duplicate"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), VectorLinear(VectorFill, Format), Precision);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorAddedCellRevisionTest, "Odyssey.Animation.Vector.AddedCellRevisesLayer", Odyssey::AnimationEditorTests::Flags)

/** A cell added to a vector layer may change the inbetweens of the other cells, which their frames do not list: the layer takes a new revision. */
bool FOdysseyAnimationVectorAddedCellRevisionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8, LayerClass, CellClass);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const First = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const Layer = First->GetLayer();
    const FOdysseyRenderingCompositionEntry Before = Layer->GetRenderingCompositionEntry();

    Layer->AddCell(CellClass);

    const FOdysseyRenderingCompositionEntry After = Layer->GetRenderingCompositionEntry();
    TestFalse(TEXT("The revision of the layer is kept"), After == Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorColorsOffCompositionTest, "Odyssey.Animation.Vector.ColorsOffKeepFinalComposition", Odyssey::AnimationEditorTests::Flags)

/** Hiding the colors of a vector layer refreshes the views and keeps the composition of the final render, which shows the colors. */
bool FOdysseyAnimationVectorColorsOffCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const Cell = FirstVectorCell(NewAnimation);
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* const Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    // The scene is drawn when first rendered: render it before reading the composition.
    Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    Render(NewAnimation, 0, EOdysseyRenderingType::Editor);
    const TArray<FOdysseyRenderingCompositionEntry> Before = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    const FGuid CellId = Cell->GetRenderingId();
    const Odyssey::AnimationEditorTests::FRenderingChangeCounter Changes(CellId);

    Layer->SetIsColored(false);
    // The editor render is drawn again with the display option when displayed.
    const TArray<FLinearColor> EditorPixels = Render(NewAnimation, 0, EOdysseyRenderingType::Editor);

    const FLinearColor ExpectedMonochrome = VectorLinear(Monochrome, Format);
    const float Precision = VectorTolerance(Format);
    CheckUniform(*this, TEXT("The editor shows the scene without its colors"), EditorPixels, ExpectedMonochrome, Precision);
    const TArray<FOdysseyRenderingCompositionEntry> After = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the cell"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorWireframeCompositionTest, "Odyssey.Animation.Vector.WireframeKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)

/** Showing the wireframe of a vector layer refreshes the views and keeps the composition of the final render, which ignores it. */
bool FOdysseyAnimationVectorWireframeCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const Cell = FirstVectorCell(NewAnimation);
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* const Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    // The scene is drawn when first rendered: render it before reading the composition.
    Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    Render(NewAnimation, 0, EOdysseyRenderingType::Editor);
    const TArray<FOdysseyRenderingCompositionEntry> Before = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    const FGuid CellId = Cell->GetRenderingId();
    const Odyssey::AnimationEditorTests::FRenderingChangeCounter Changes(CellId);

    Layer->SetIsWireframe(true);
    // The editor render is drawn again with the display option when displayed.
    const TArray<FLinearColor> EditorPixels = Render(NewAnimation, 0, EOdysseyRenderingType::Editor);

    // The scene has no path: the wireframe draws nothing over the background.
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    const float Precision = VectorTolerance(Format);
    CheckUniform(*this, TEXT("The editor shows the background of the scene"), EditorPixels, ExpectedFill, Precision);
    const TArray<FOdysseyRenderingCompositionEntry> After = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the cell"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDisplayOptionsPlayerTest, "Odyssey.Animation.Vector.DisplayOptionsFollowPlayerRenderType", Odyssey::AnimationEditorTests::Flags)

/**
 * A player shows the display options of a vector layer while it renders for the editor, not while it renders the final frames,
 * e.g. when playing: switching back to editor renders shows them again.
 */
bool FOdysseyAnimationVectorDisplayOptionsPlayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = VectorTolerance(Format);
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    Layer->SetIsColored(false);

    // A player has no render target before it is asked for: setting its animation renders nothing, whatever its render type.
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakePlayer(Animation.Get());
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();
    Player->SetRenderType(EOdysseyRenderingType::Editor);
    // The first call creates the render target and renders the frame of the player; the player then updates its render
    // target when it ticks, as in the editor: each read ticks it first.
    Player->GetRenderTarget();

    const FLinearColor ExpectedMonochrome = VectorLinear(Monochrome, Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    const TArray<FLinearColor> Editor = ReadUpdatedPixels(Player);
    CheckUniform(*this, TEXT("Editor renders show the scene without its colors"), Editor, ExpectedMonochrome, Precision);
    Player->SetRenderType(EOdysseyRenderingType::Render);
    const TArray<FLinearColor> Final = ReadUpdatedPixels(Player);
    CheckUniform(*this, TEXT("Final renders show the scene in its colors"), Final, ExpectedFill, Precision);
    Player->SetRenderType(EOdysseyRenderingType::Editor);
    const TArray<FLinearColor> EditorAgain = ReadUpdatedPixels(Player);
    CheckUniform(*this, TEXT("Back to editor renders, the scene is shown without its colors again"), EditorAgain, ExpectedMonochrome, Precision);
    return true;
}
#endif
