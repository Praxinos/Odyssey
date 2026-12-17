// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorAnimationImport.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyImportTexturesParameters.h"
#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::PainterEditorAnimationImportTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPainterEditorAnimationImportWithoutLayerStackTest, "Odyssey.PainterEditor.AnimationImport.DoesNotCreateLayerStack", Odyssey::PainterEditorAnimationImportTests::TestFlags)
/** Importing a texture in an animation that has no layer stack imports nothing and leaves the animation without source. */
bool FOdysseyPainterEditorAnimationImportWithoutLayerStackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PainterEditorTests;
    const FIntPoint Size(8, 8);
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewObject<UOdysseyAnimation>(TransientPackage));
    Animation->Init(Size.X, Size.Y, EOdysseyAnimationFormat::BGRA8, 24.f);

    const FTestTexture Source = MakeFilledTestTexture(Size, FColor::Red, EEncoding::SRGB, {});
    FOdysseyImportTexturesParameters Import;
    Import.Init(TArray<UTexture2D*>{ Source.Texture.Get() }, Size.X, Size.Y);
    const FOdysseyPainterEditorAnimationImportResult Result = FOdysseyPainterEditorAnimationImport::ImportTextureSequence(Animation.Get(), Import);

    TestNull(TEXT("The import does not create the layer stack of the animation"), Animation->GetSource());
    TestEqual(TEXT("No layer is imported without layer stack"), Result.mImportedLayers.Num(), 0);
    TestEqual(TEXT("No cell is imported without layer stack"), Result.mImportedCells.Num(), 0);
    return true;
}

#endif
