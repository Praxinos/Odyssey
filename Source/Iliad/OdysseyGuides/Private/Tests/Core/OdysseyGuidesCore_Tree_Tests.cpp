// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Tests/OdysseyGuidesTestUtils.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeGroupAtFirstGuideTest, "Odyssey.Guides.Tree.GroupPutsGuidesInFolderAtFirstGuidePlace", TestFlags)
bool FOdysseyGuidesTreeGroupAtFirstGuideTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    AddLine(*Tree, nullptr, TEXT("A"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, nullptr, TEXT("B"));
    AddLine(*Tree, nullptr, TEXT("C"));
    UOdysseyPainterEditorGuide* D = AddLine(*Tree, nullptr, TEXT("D"));

    UOdysseyPainterEditorGuideFolder* Folder = Tree->GroupGuides({ B, D });
    if (!TestNotNull(TEXT("Folder"), Folder))
        return false;
    Folder->Name = FText::FromStringView(TEXTVIEW("F"));

    TestEqual(TEXT("Tree"), DescribeTree(*Tree), TEXT("A,F[B,D],C"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeGroupAcrossFoldersTest, "Odyssey.Guides.Tree.GroupTakesGuidesFromDifferentFolders", TestFlags)
bool FOdysseyGuidesTreeGroupAcrossFoldersTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    AddLine(*Tree, nullptr, TEXT("A"));
    UOdysseyPainterEditorGuideFolder* E = AddFolder(*Tree, nullptr, TEXT("E"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, E, TEXT("B"));
    AddLine(*Tree, E, TEXT("C"));
    UOdysseyPainterEditorGuide* D = AddLine(*Tree, nullptr, TEXT("D"));

    TArray<UOdysseyPainterEditorGuide*> Ordered;
    Tree->GetOutermostInOrder({ D, B }, Ordered);
    UOdysseyPainterEditorGuideFolder* Folder = Tree->GroupGuides(Ordered);
    if (!TestNotNull(TEXT("Folder"), Folder))
        return false;
    Folder->Name = FText::FromStringView(TEXTVIEW("F"));

    // The folder takes the place of B, the first guide in display order, inside E.
    TestEqual(TEXT("Tree"), DescribeTree(*Tree), TEXT("A,E[F[B,D],C]"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeUngroupTest, "Odyssey.Guides.Tree.UngroupPutsContentAtFolderPlace", TestFlags)
bool FOdysseyGuidesTreeUngroupTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    AddLine(*Tree, nullptr, TEXT("A"));
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    AddLine(*Tree, Folder, TEXT("B"));
    AddLine(*Tree, Folder, TEXT("C"));
    AddLine(*Tree, nullptr, TEXT("D"));

    TestTrue(TEXT("Ungrouped"), Tree->UngroupFolder(Folder));
    TestEqual(TEXT("Tree"), DescribeTree(*Tree), TEXT("A,B,C,D"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeOutermostOrderTest, "Odyssey.Guides.Tree.OutermostInOrderFollowsDisplayOrder", TestFlags)
bool FOdysseyGuidesTreeOutermostOrderTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuide* A = AddLine(*Tree, nullptr, TEXT("A"));
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Folder, TEXT("B"));
    UOdysseyPainterEditorGuide* C = AddLine(*Tree, nullptr, TEXT("C"));

    TArray<UOdysseyPainterEditorGuide*> Ordered;
    Tree->GetOutermostInOrder({ C, B, A }, Ordered);
    TestEqual(TEXT("Guides"), DescribeGuides(Ordered), TEXT("A,B,C"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeOutermostNestedTest, "Odyssey.Guides.Tree.OutermostInOrderLeavesOutContentOfGivenFolder", TestFlags)
bool FOdysseyGuidesTreeOutermostNestedTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Folder, TEXT("B"));

    TArray<UOdysseyPainterEditorGuide*> Ordered;
    Tree->GetOutermostInOrder({ B, Folder }, Ordered);
    TestEqual(TEXT("Guides"), DescribeGuides(Ordered), TEXT("F"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeRemoveFolderTest, "Odyssey.Guides.Tree.RemoveFolderRemovesItsContent", TestFlags)
bool FOdysseyGuidesTreeRemoveFolderTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    AddLine(*Tree, nullptr, TEXT("A"));
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Folder, TEXT("B"));

    TestTrue(TEXT("Removed"), Tree->RemoveGuide(Folder));
    TestFalse(TEXT("Content still in tree"), Tree->Contains(B));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeDuplicateTest, "Odyssey.Guides.Tree.DuplicateInsertsCopyAfterOriginal", TestFlags)
bool FOdysseyGuidesTreeDuplicateTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuide* A = AddLine(*Tree, nullptr, TEXT("A"));
    AddLine(*Tree, nullptr, TEXT("B"));

    UOdysseyPainterEditorGuide* Copy = Tree->DuplicateGuide(A);
    if (!TestNotNull(TEXT("Copy"), Copy))
        return false;
    Copy->Name = FText::FromStringView(TEXTVIEW("A2"));

    TestEqual(TEXT("Tree"), DescribeTree(*Tree), TEXT("A,A2,B"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeCopyFolderTest, "Odyssey.Guides.Tree.CopiedFolderHasItsOwnContent", TestFlags)
bool FOdysseyGuidesTreeCopyFolderTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Folder, TEXT("B"));

    UOdysseyPainterEditorGuideFolder* Copy = Cast<UOdysseyPainterEditorGuideFolder>(UOdysseyPainterEditorGuideTree::CopyGuide(*Folder, Tree));
    if (!TestNotNull(TEXT("Copy"), Copy) || !TestEqual(TEXT("Copied content"), Copy->Children.Num(), 1))
        return false;

    // Renaming the copied child must leave the original one untouched.
    Copy->Children[0]->Name = FText::FromStringView(TEXTVIEW("B2"));
    TestEqual(TEXT("Original child name"), B->Name.ToString(), TEXT("B"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeShowOnlyTest, "Odyssey.Guides.Tree.ShowOnlyHidesOtherGuides", TestFlags)
bool FOdysseyGuidesTreeShowOnlyTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    AddLine(*Tree, nullptr, TEXT("A"));
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Folder, TEXT("B"));
    AddLine(*Tree, Folder, TEXT("C"));
    AddLine(*Tree, nullptr, TEXT("D"));

    Tree->ShowOnly({ B });

    TArray<UOdysseyPainterEditorGuide*> Visible;
    Tree->GetVisibleGuides(Visible);
    TestEqual(TEXT("Visible guides"), DescribeGuides(Visible), TEXT("B"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeShowOnlyFolderTest, "Odyssey.Guides.Tree.ShowOnlyFolderKeepsItsHiddenContentHidden", TestFlags)
bool FOdysseyGuidesTreeShowOnlyFolderTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuideFolder* Folder = AddFolder(*Tree, nullptr, TEXT("F"));
    AddLine(*Tree, Folder, TEXT("B"));
    UOdysseyPainterEditorGuide* C = AddLine(*Tree, Folder, TEXT("C"));
    AddLine(*Tree, nullptr, TEXT("D"));
    C->bVisible = false;

    Tree->ShowOnly({ Folder });

    TArray<UOdysseyPainterEditorGuide*> Visible;
    Tree->GetVisibleGuides(Visible);
    TestEqual(TEXT("Visible guides"), DescribeGuides(Visible), TEXT("B"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeHiddenFolderTest, "Odyssey.Guides.Tree.HiddenFolderHidesItsContent", TestFlags)
bool FOdysseyGuidesTreeHiddenFolderTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuideFolder* Outer = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuideFolder* Inner = AddFolder(*Tree, Outer, TEXT("G"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Inner, TEXT("B"));
    Outer->bVisible = false;

    TestFalse(TEXT("Guide two folders below a hidden folder is visible"), B->IsVisibleRecursively());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTreeLockedFolderTest, "Odyssey.Guides.Tree.LockedFolderLocksItsContent", TestFlags)
bool FOdysseyGuidesTreeLockedFolderTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorGuideTree* Tree = CreateTree();
    UOdysseyPainterEditorGuideFolder* Outer = AddFolder(*Tree, nullptr, TEXT("F"));
    UOdysseyPainterEditorGuideFolder* Inner = AddFolder(*Tree, Outer, TEXT("G"));
    UOdysseyPainterEditorGuide* B = AddLine(*Tree, Inner, TEXT("B"));
    Outer->bLocked = true;

    TestTrue(TEXT("Guide two folders below a locked folder is locked"), B->IsLockedRecursively());
    return true;
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
