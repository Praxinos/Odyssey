// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Editing/OdysseyRasterEditSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyTiledImage.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::ImagingUndoRasterEditSessionTests
{
using Odyssey::ImagingTests::BeginImageEditSession;
using Odyssey::ImagingTests::ClearEditSessionTarget;
using Odyssey::ImagingTests::FillEditSessionPixels;
using Odyssey::ImagingTests::MakeEditSessionImage;
using Odyssey::ImagingTests::MakeEditSessionImagePixels;
using Odyssey::ImagingTests::ReadEditSessionImage;
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
constexpr int32 TestSize = Odyssey::ImagingTests::EditSessionImageSize;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionCommitIsUndoableTest, "Odyssey.Imaging.RasterEditSession.CommitIsUndoable", Odyssey::ImagingUndoRasterEditSessionTests::TestFlags)
/** A commit made within a transaction is undone as one change, which restores the pixels of the tiles. */
bool FOdysseyRasterEditSessionCommitIsUndoableTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingUndoRasterEditSessionTests;
    if (!GEditor)
    {
        AddError(TEXT("The undo of a commit needs the editor."));
        return false;
    }

    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const FIntRect Erased(10, 10, 20, 20);
    ClearEditSessionTarget(*Session, Erased);
    bool bCommitted = false;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyRasterEditSessionTests", "Commit", "Commit edit session"));
        bCommitted = Session->Commit({ Erased });
    }

    if (!TestTrue(TEXT("Commit the session"), bCommitted))
    {
        return false;
    }

    // Without a committed edit, an undo restoring the original pixels would prove nothing.
    TArray<FLinearColor> ExpectedCommitted = MakeEditSessionImagePixels();
    FillEditSessionPixels(ExpectedCommitted, Erased, FLinearColor::Transparent);
    const TArray<FLinearColor> CommittedPixels = ReadEditSessionImage(*Image);
    if (!Odyssey::ImagingTests::ComparePixels(*this, TEXT("The tiles hold the edit before the undo"), ExpectedCommitted, CommittedPixels, TestSize))
    {
        return false;
    }

    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the commit"), bUndone);
    const TArray<FLinearColor> ExpectedUndone = MakeEditSessionImagePixels();
    const TArray<FLinearColor> UndonePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("Undone commit"), ExpectedUndone, UndonePixels, TestSize);
    return true;
}

#endif
