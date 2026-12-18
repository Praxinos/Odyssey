// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "TextureCompiler.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyColorConversionPass.h"
#include "OdysseyLayer.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureUndoColorTests
{
using Odyssey::TextureTests::AddBlendedLayerPair;
using Odyssey::TextureTests::AddLayerStack;
using Odyssey::TextureTests::CompareBytes;
using Odyssey::TextureTests::ECompositingColors;
using Odyssey::TextureTests::FBlendedLayerPair;
using Odyssey::TextureTests::FScopedTestTransactionBuffer;
using Odyssey::TextureTests::MakeTexture;
using Odyssey::TextureTests::ReadTextureBytes;
using Odyssey::TextureTests::SetSRGB;
constexpr int32 Width = Odyssey::TextureTests::ColorPatternWidth;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorSRGBToggleUndoTest, "Odyssey.Texture.Color.SRGBToggleUndo", Odyssey::TextureUndoColorTests::Flags)

/** Undoing and redoing a change of the sRGB setting of a texture gives back the pixels of its layers, with both policies. */
bool FOdysseyTextureColorSRGBToggleUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoColorTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
    for (const EOdysseyTextureSRGBChangePolicy Policy : { EOdysseyTextureSRGBChangePolicy::KeepBytes, EOdysseyTextureSRGBChangePolicy::KeepColors })
    {
        const TCHAR* PolicyName = Policy == EOdysseyTextureSRGBChangePolicy::KeepBytes ? TEXT("keep bytes") : TEXT("keep colors");
        TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
        UOdysseyTextureLayerStackUserData* UserData = AddLayerStack(Texture.Get());
        UserData->SRGBChangePolicy = Policy;
        UOdysseyTextureLayerImageRaster* Layer = CastChecked<UOdysseyTextureLayerImageRaster>(UserData->LayerStack->GetCurrentLayer());
        const TArray<FColor> Before = ReadTextureBytes(Texture.Get(), UserData->LayerStack);
        TArray<FColor> AfterChange;
        {
            FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureColorTests", "ToggleSRGB", "Toggle sRGB"));
            Texture->Modify();
            SetSRGB(Texture.Get(), false);
            AfterChange = ReadTextureBytes(Texture.Get(), UserData->LayerStack);
        }

        if (!TestTrue(FString::Printf(TEXT("Undo the sRGB change (%s)"), PolicyName), GEditor->UndoTransaction()))
        {
            continue;
        }
        FTextureCompilingManager::Get().FinishCompilation({ Texture.Get() });
        TestTrue(FString::Printf(TEXT("Undo restores the sRGB setting (%s)"), PolicyName), Texture->SRGB != 0);
        CompareBytes(*this, *FString::Printf(TEXT("Undo gives back the pixels (%s)"), PolicyName),
            [&Before](int32 X, int32 Y) { return Before[Y * Width + X]; }, ReadTextureBytes(Texture.Get(), UserData->LayerStack), 0);
        TestEqual(FString::Printf(TEXT("Undo gives back the format of the layer (%s)"), PolicyName), Layer->GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);

        if (!TestTrue(FString::Printf(TEXT("Redo the sRGB change (%s)"), PolicyName), GEditor->RedoTransaction()))
        {
            continue;
        }
        FTextureCompilingManager::Get().FinishCompilation({ Texture.Get() });
        TestTrue(FString::Printf(TEXT("Redo changes the sRGB setting again (%s)"), PolicyName), Texture->SRGB == 0);
        CompareBytes(*this, *FString::Printf(TEXT("Redo gives back the converted pixels (%s)"), PolicyName),
            [&AfterChange](int32 X, int32 Y) { return AfterChange[Y * Width + X]; }, ReadTextureBytes(Texture.Get(), UserData->LayerStack), 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorMergeUndoTest, "Odyssey.Texture.Color.MergeUndo", Odyssey::TextureUndoColorTests::Flags)

/**
 * Undoing a merge of layers gives back the layers and the bytes they were blended into,
 * whether the layers of the sRGB texture are blended with encoded or linear colors.
 * Odyssey.Texture.Color.MergeKeepsBlendedColors checks the merge itself.
 */
bool FOdysseyTextureColorMergeUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoColorTests;
    // The conversions are OpenColorIO transforms, compiled on first use.
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }
    const FScopedTestTransactionBuffer TransactionBuffer;
    for (const ECompositingColors Compositing : { ECompositingColors::Encoded, ECompositingColors::Linear })
    {
        TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
        const FBlendedLayerPair Layers = AddBlendedLayerPair(Texture.Get(), Compositing);
        UOdysseyTextureLayerStack* const Stack = Layers.Stack;
        const TArray<FColor> Blended = ReadTextureBytes(Texture.Get(), Stack);
        const int32 LayerCount = Stack->GetLayers().Num();
        TFunction<FColor(int32, int32)> Expected = [&Blended](int32 X, int32 Y) -> FColor
        {
            return Blended[Y * Width + X];
        };

        UOdysseyLayer* Merged = nullptr;
        {
            FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureColorTests", "Merge", "Merge layers"));
            Merged = Stack->MergeLayers({ Layers.Bottom, Layers.Top });
        }
        const TCHAR* Mode = TEXT("encoded compositing");
        if (Compositing == ECompositingColors::Linear)
        {
            Mode = TEXT("linear compositing");
        }

        if (!Merged)
        {
            AddError(FString::Printf(TEXT("Cannot undo the merge with %s: the layers are not merged"), Mode));
            return false;
        }

        TestTrue(TEXT("Undo the merge"), GEditor->UndoTransaction());
        TestEqual(TEXT("Undo restores the layers"), Stack->GetLayers().Num(), LayerCount);
        CompareBytes(*this, *FString::Printf(TEXT("Undone merge with %s"), Mode), Expected, ReadTextureBytes(Texture.Get(), Stack), 1);
    }
    return true;
}

#endif
