// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "NamingTokensEngineSubsystem.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationNamingTokens.h"
#include "OdysseyLayer.h"
#include "OdysseyAnimationEditorData.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationEditorCoreNamingTokensTests
{
/**
 * Evaluates the current layer name token of an animation through the naming tokens subsystem and replaces OutText with the result.
 * Reports an error, returns false and leaves OutText unchanged when the engine has no naming tokens subsystem.
 */
bool EvaluateCurrentLayerName(FAutomationTestBase& Test, const TNotNull<UOdysseyAnimation*> Animation, FString& OutText)
{
    UNamingTokensEngineSubsystem* NamingTokensSubsystem = nullptr;
    if (GEngine != nullptr)
    {
        NamingTokensSubsystem = GEngine->GetEngineSubsystem<UNamingTokensEngineSubsystem>();
    }

    if (NamingTokensSubsystem == nullptr)
    {
        Test.AddError(TEXT("The engine has no naming tokens subsystem: the token cannot be evaluated."));
        return false;
    }

    FNamingTokenFilterArgs Filter;
    Filter.AdditionalNamespacesToInclude.Add(UOdysseyAnimationNamingTokens::TokenNamespace);
    const FString Template = TEXT("{odysseyAnimation:currentLayerName}");

    UOdysseyAnimationNamingTokensContext* const NewContext = NewObject<UOdysseyAnimationNamingTokensContext>();
    const TStrongObjectPtr<UOdysseyAnimationNamingTokensContext> Context(NewContext);
    UOdysseyAnimation* const ContextAnimation = Animation;
    Context->Animation = ContextAnimation;
    TArray<UObject*> Contexts;
    Contexts.Add(NewContext);

    const FNamingTokenResultData Result = NamingTokensSubsystem->EvaluateTokenString(Template, Filter, Contexts);
    OutText = Result.EvaluatedText.ToString();
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCurrentLayerNameEmptyTest, "Odyssey.Animation.NamingTokens.CurrentLayerName.EmptyWithoutLayerStack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The current layer name token of an animation without a layer stack is empty. */
bool FOdysseyAnimationCurrentLayerNameEmptyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreNamingTokensTests;
    // An animation without source has no layer stack yet.
    const TStrongObjectPtr<UOdysseyAnimation> Animation = Odyssey::AnimationEditorTests::MakeAnimationWithoutSource();

    FString EvaluatedText;
    if (!EvaluateCurrentLayerName(*this, Animation.Get(), EvaluatedText))
    {
        return false;
    }

    TestEqual(TEXT("Animation without editor data has no current layer name"), EvaluatedText, FString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCurrentLayerNameNoCreationTest, "Odyssey.Animation.NamingTokens.CurrentLayerName.DoesNotCreateLayerStack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Evaluating the current layer name token of an animation without a layer stack does not create the layer stack. */
bool FOdysseyAnimationCurrentLayerNameNoCreationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreNamingTokensTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = Odyssey::AnimationEditorTests::MakeAnimationWithoutSource();
    const IOdysseyAnimationSource* const SourceBefore = Animation->GetSource();
    if (!TestNull(TEXT("Animation has no layer stack before the evaluation"), SourceBefore))
    {
        return false;
    }

    FString EvaluatedText;
    if (!EvaluateCurrentLayerName(*this, Animation.Get(), EvaluatedText))
    {
        return false;
    }

    const IOdysseyAnimationSource* const SourceAfter = Animation->GetSource();
    TestNull(TEXT("Evaluating the token does not create the layer stack"), SourceAfter);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCurrentLayerNameTest, "Odyssey.Animation.NamingTokens.CurrentLayerName.GivesNameOfCurrentLayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The current layer name token of an animation is the name of the current layer of its layer stack. */
bool FOdysseyAnimationCurrentLayerNameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreNamingTokensTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = Odyssey::AnimationEditorTests::MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(AnimationObject);
    if (!TestNotNull(TEXT("Animation layer stack"), LayerStack))
    {
        return false;
    }

    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const Layer = LayerStack->AddLayer(RasterLayerClass);
    if (!TestNotNull(TEXT("Added layer"), Layer))
    {
        return false;
    }

    const FText LayerName = FText::FromStringView(TEXTVIEW("NamingTokenLayer"));
    Layer->SetLayerName(LayerName);
    LayerStack->SetCurrentLayer(Layer);

    FString EvaluatedText;
    if (!EvaluateCurrentLayerName(*this, AnimationObject, EvaluatedText))
    {
        return false;
    }

    TestEqual(TEXT("Token returns the current layer name of the editor data"), EvaluatedText, FString(TEXT("NamingTokenLayer")));
    return true;
}

#endif
