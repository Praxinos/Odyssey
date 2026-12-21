// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/AssetUserData.h"
#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorGuideTree.generated.h"

class UOdysseyPainterEditorGuideFolder;

/** What UOdysseyPainterEditorGuideTree::VisitGuides does after visiting a guide. */
enum class EOdysseyPainterEditorGuideVisit : uint8
{
    /** Visits the guide's children if it is a folder, then the following guides. */
    Continue,
    /** Goes on with the following guides without visiting the guide's children. */
    SkipChildren,
    /** Ends the visit. */
    Stop
};

/** A guide or folder as a row of a tree view, with its folder depth (0 at the root). */
struct FOdysseyPainterEditorGuideTreeRow
{
    /** Guide or folder shown by the row. */
    UOdysseyPainterEditorGuide* Guide = nullptr;
    /** Number of folders holding the guide, 0 at the root. */
    int32 Depth = 0;
};

/**
 * Asset-owned tree of instanced visual guides. Stored directly on animations and as asset user data on textures.
 * Folders hold the rest of the tree. Every guide, at any depth, is instanced beneath this tree.
 */
UCLASS(BlueprintType)
class ODYSSEYGUIDES_API UOdysseyPainterEditorGuideTree : public UAssetUserData
{
    GENERATED_BODY()

public:
    /** Copies InGuide beneath InOuter, and the content of a folder recursively. The copy is not inserted in any tree. */
    static UOdysseyPainterEditorGuide* CopyGuide(const UOdysseyPainterEditorGuide& InGuide, UObject* InOuter);

    /** Guides are editor-only and never cooked. */
    virtual bool IsEditorOnly() const override { return true; }

    /** Calls InVisitor on every guide and folder depth first, in display order, with its folder depth (0 at the root). */
    void VisitGuides(TFunctionRef<EOdysseyPainterEditorGuideVisit(UOdysseyPainterEditorGuide& InGuide, int32 InDepth)> InVisitor) const;
    /** Appends the guides that are drawn, in display order: visible, not inside a hidden folder, and not folders. */
    void GetVisibleGuides(TArray<UOdysseyPainterEditorGuide*>& OutGuides) const;
    /** Appends the guides and folders that a collapsed folder does not hide, depth first in display order. */
    void GetExpandedRows(TArray<FOdysseyPainterEditorGuideTreeRow>& OutRows) const;
    /** Appends the guides of InGuides that are in the tree, in display order, leaving out those inside a folder of InGuides. */
    void GetOutermostInOrder(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides, TArray<UOdysseyPainterEditorGuide*>& OutGuides) const;
    /** Whether InGuide is in the tree, at any depth. */
    bool Contains(const UOdysseyPainterEditorGuide* InGuide) const;
    /** Returns the folder holding InGuide, or null if InGuide is at the root or not in the tree. */
    UOdysseyPainterEditorGuideFolder* FindParentFolder(const UOdysseyPainterEditorGuide* InGuide) const;
    /** Whether InAncestor is a folder holding InGuide, at any depth. */
    bool IsInside(const UOdysseyPainterEditorGuide* InGuide, const UOdysseyPainterEditorGuide* InAncestor) const;
    /** Returns the children of InFolder, or the root guides for a null folder. */
    TArray<TObjectPtr<UOdysseyPainterEditorGuide>>& GetChildren(UOdysseyPainterEditorGuideFolder* InFolder);

    // Edits record undo on the folder or tree whose children change. Callers open the transaction.

    /** Removes InGuide, with its children if it is a folder, from wherever it is. Returns false if it is not in the tree. */
    bool RemoveGuide(UOdysseyPainterEditorGuide* InGuide);
    /** Inserts InGuide at InIndex among the children of InFolder, or among the root guides for a null folder. */
    void InsertGuide(UOdysseyPainterEditorGuide* InGuide, UOdysseyPainterEditorGuideFolder* InFolder, int32 InIndex);
    /** Inserts a copy of InGuide, with the copied content of a folder, just after it. Returns the copy, or null if InGuide is not in the tree. */
    UOdysseyPainterEditorGuide* DuplicateGuide(UOdysseyPainterEditorGuide* InGuide);
    /**
     * Puts InGuides in a new folder, in their order, at the place of the first one. InGuides come from GetOutermostInOrder.
     * Returns the folder, or null if InGuides is empty.
     */
    UOdysseyPainterEditorGuideFolder* GroupGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);
    /** Replaces InFolder with its content, in the same order. Returns false if InFolder is not in the tree. */
    bool UngroupFolder(UOdysseyPainterEditorGuideFolder* InFolder);
    /** Hides every guide and folder except InGuides, their content and their folders, which are shown. */
    void ShowOnly(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);
    /** Shows every guide and folder. */
    void ShowAll();

private:
    /** Sets InGuide's own visibility, recording undo only when it changes. */
    static void SetGuideVisibility(UOdysseyPainterEditorGuide& InGuide, bool bInVisible);
    /** Visits InGuides and their folders' children depth first, as VisitGuides does. Returns false once InVisitor asked to stop. */
    static bool VisitGuideArray(const TArray<TObjectPtr<UOdysseyPainterEditorGuide>>& InGuides, int32 InDepth, TFunctionRef<EOdysseyPainterEditorGuideVisit(UOdysseyPainterEditorGuide&, int32)> InVisitor);
    /** Records undo for a change to the children of InFolder, or of the root for a null folder. */
    void ModifyContainer(UOdysseyPainterEditorGuideFolder* InFolder);

public:
    /** Root guides and folders in display order. */
    UPROPERTY(EditAnywhere, Instanced, Category="Guides")
    TArray<TObjectPtr<UOdysseyPainterEditorGuide>> Guides;
};
