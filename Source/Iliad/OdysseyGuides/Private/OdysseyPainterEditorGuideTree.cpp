// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideTree.h"

#include "OdysseyPainterEditorGuideFolder.h"

void UOdysseyPainterEditorGuideTree::VisitGuides(TFunctionRef<EOdysseyPainterEditorGuideVisit(UOdysseyPainterEditorGuide&, int32)> InVisitor) const
{
    VisitGuideArray(Guides, 0, InVisitor);
}

bool UOdysseyPainterEditorGuideTree::VisitGuideArray(const TArray<TObjectPtr<UOdysseyPainterEditorGuide>>& InGuides, int32 InDepth, TFunctionRef<EOdysseyPainterEditorGuideVisit(UOdysseyPainterEditorGuide&, int32)> InVisitor)
{
    for (UOdysseyPainterEditorGuide* Guide : InGuides)
    {
        if (!Guide)
            continue;

        const EOdysseyPainterEditorGuideVisit Visit = InVisitor(*Guide, InDepth);
        if (Visit == EOdysseyPainterEditorGuideVisit::Stop)
            return false;

        const UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(Guide);
        if (Folder && Visit == EOdysseyPainterEditorGuideVisit::Continue && !VisitGuideArray(Folder->Children, InDepth + 1, InVisitor))
            return false;
    }
    return true;
}

void UOdysseyPainterEditorGuideTree::GetVisibleGuides(TArray<UOdysseyPainterEditorGuide*>& OutGuides) const
{
    VisitGuides([&OutGuides](UOdysseyPainterEditorGuide& InGuide, int32)
    {
        if (!InGuide.bVisible)
            return EOdysseyPainterEditorGuideVisit::SkipChildren;
        if (!InGuide.IsA<UOdysseyPainterEditorGuideFolder>())
            OutGuides.Add(&InGuide);
        return EOdysseyPainterEditorGuideVisit::Continue;
    });
}

void UOdysseyPainterEditorGuideTree::GetExpandedRows(TArray<FOdysseyPainterEditorGuideTreeRow>& OutRows) const
{
    VisitGuides([&OutRows](UOdysseyPainterEditorGuide& InGuide, int32 InDepth)
    {
        FOdysseyPainterEditorGuideTreeRow Row;
        Row.Guide = &InGuide;
        Row.Depth = InDepth;
        OutRows.Add(Row);

        const UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(&InGuide);
        if (Folder && !Folder->bExpanded)
            return EOdysseyPainterEditorGuideVisit::SkipChildren;
        return EOdysseyPainterEditorGuideVisit::Continue;
    });
}

void UOdysseyPainterEditorGuideTree::GetOutermostInOrder(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides, TArray<UOdysseyPainterEditorGuide*>& OutGuides) const
{
    VisitGuides([InGuides, &OutGuides](UOdysseyPainterEditorGuide& InVisited, int32)
    {
        if (!InGuides.Contains(&InVisited))
            return EOdysseyPainterEditorGuideVisit::Continue;
        OutGuides.Add(&InVisited);
        return EOdysseyPainterEditorGuideVisit::SkipChildren;
    });
}

bool UOdysseyPainterEditorGuideTree::Contains(const UOdysseyPainterEditorGuide* InGuide) const
{
    bool bFound = false;
    VisitGuides([InGuide, &bFound](UOdysseyPainterEditorGuide& InVisited, int32)
    {
        bFound = &InVisited == InGuide;
        return bFound ? EOdysseyPainterEditorGuideVisit::Stop : EOdysseyPainterEditorGuideVisit::Continue;
    });
    return bFound;
}

UOdysseyPainterEditorGuideFolder* UOdysseyPainterEditorGuideTree::FindParentFolder(const UOdysseyPainterEditorGuide* InGuide) const
{
    UOdysseyPainterEditorGuideFolder* Parent = nullptr;
    VisitGuides([InGuide, &Parent](UOdysseyPainterEditorGuide& InVisited, int32)
    {
        UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(&InVisited);
        if (Folder && Folder->Children.Contains(InGuide))
        {
            Parent = Folder;
            return EOdysseyPainterEditorGuideVisit::Stop;
        }
        return EOdysseyPainterEditorGuideVisit::Continue;
    });
    return Parent;
}

bool UOdysseyPainterEditorGuideTree::IsInside(const UOdysseyPainterEditorGuide* InGuide, const UOdysseyPainterEditorGuide* InAncestor) const
{
    for (const UOdysseyPainterEditorGuideFolder* Parent = FindParentFolder(InGuide); Parent; Parent = FindParentFolder(Parent))
    {
        if (Parent == InAncestor)
            return true;
    }
    return false;
}

TArray<TObjectPtr<UOdysseyPainterEditorGuide>>& UOdysseyPainterEditorGuideTree::GetChildren(UOdysseyPainterEditorGuideFolder* InFolder)
{
    return InFolder ? InFolder->Children : Guides;
}

bool UOdysseyPainterEditorGuideTree::RemoveGuide(UOdysseyPainterEditorGuide* InGuide)
{
    UOdysseyPainterEditorGuideFolder* Parent = FindParentFolder(InGuide);
    TArray<TObjectPtr<UOdysseyPainterEditorGuide>>& Siblings = GetChildren(Parent);
    if (!Siblings.Contains(InGuide))
        return false;

    ModifyContainer(Parent);
    Siblings.Remove(InGuide);
    return true;
}

void UOdysseyPainterEditorGuideTree::InsertGuide(UOdysseyPainterEditorGuide* InGuide, UOdysseyPainterEditorGuideFolder* InFolder, int32 InIndex)
{
    TArray<TObjectPtr<UOdysseyPainterEditorGuide>>& Siblings = GetChildren(InFolder);
    ModifyContainer(InFolder);
    Siblings.Insert(InGuide, FMath::Clamp(InIndex, 0, Siblings.Num()));
}

UOdysseyPainterEditorGuide* UOdysseyPainterEditorGuideTree::DuplicateGuide(UOdysseyPainterEditorGuide* InGuide)
{
    if (!InGuide || !Contains(InGuide))
        return nullptr;

    UOdysseyPainterEditorGuideFolder* Parent = FindParentFolder(InGuide);
    UOdysseyPainterEditorGuide* Copy = CopyGuide(*InGuide, this);
    InsertGuide(Copy, Parent, GetChildren(Parent).IndexOfByKey(InGuide) + 1);
    return Copy;
}

UOdysseyPainterEditorGuideFolder* UOdysseyPainterEditorGuideTree::GroupGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides)
{
    if (InGuides.IsEmpty())
        return nullptr;

    // The guides come in display order, so none of the others is placed before the first one among its siblings and
    // removing them does not move its index. Its folder is not one of them either, or the first one would be left out.
    UOdysseyPainterEditorGuide* FirstGuide = InGuides[0];
    UOdysseyPainterEditorGuideFolder* Parent = FindParentFolder(FirstGuide);
    const int32 Index = GetChildren(Parent).IndexOfByKey(FirstGuide);

    UOdysseyPainterEditorGuideFolder* Folder = NewObject<UOdysseyPainterEditorGuideFolder>(this, NAME_None, RF_Transactional);
    for (UOdysseyPainterEditorGuide* Guide : InGuides)
    {
        if (RemoveGuide(Guide))
            Folder->Children.Add(Guide);
    }
    InsertGuide(Folder, Parent, Index);
    return Folder;
}

bool UOdysseyPainterEditorGuideTree::UngroupFolder(UOdysseyPainterEditorGuideFolder* InFolder)
{
    if (!InFolder || !Contains(InFolder))
        return false;

    UOdysseyPainterEditorGuideFolder* Parent = FindParentFolder(InFolder);
    const int32 Index = GetChildren(Parent).IndexOfByKey(InFolder);
    RemoveGuide(InFolder);

    InFolder->Modify();
    const TArray<TObjectPtr<UOdysseyPainterEditorGuide>> Content = MoveTemp(InFolder->Children);
    InFolder->Children.Reset();
    for (int32 ContentIndex = 0; ContentIndex < Content.Num(); ++ContentIndex)
        InsertGuide(Content[ContentIndex], Parent, Index + ContentIndex);
    return true;
}

void UOdysseyPainterEditorGuideTree::ShowOnly(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides)
{
    // Only the topmost guides to hide are hidden: what they contain keeps its own visibility for a later Show All.
    VisitGuides([this, InGuides](UOdysseyPainterEditorGuide& InVisited, int32)
    {
        if (InGuides.Contains(&InVisited))
        {
            SetGuideVisibility(InVisited, true);
            return EOdysseyPainterEditorGuideVisit::SkipChildren;
        }
        const bool bIsFolderOfGuide = InGuides.ContainsByPredicate([this, &InVisited](const UOdysseyPainterEditorGuide* InGuide) { return IsInside(InGuide, &InVisited); });
        SetGuideVisibility(InVisited, bIsFolderOfGuide);
        return bIsFolderOfGuide ? EOdysseyPainterEditorGuideVisit::Continue : EOdysseyPainterEditorGuideVisit::SkipChildren;
    });
}

void UOdysseyPainterEditorGuideTree::ShowAll()
{
    VisitGuides([](UOdysseyPainterEditorGuide& InVisited, int32)
    {
        SetGuideVisibility(InVisited, true);
        return EOdysseyPainterEditorGuideVisit::Continue;
    });
}

UOdysseyPainterEditorGuide* UOdysseyPainterEditorGuideTree::CopyGuide(const UOdysseyPainterEditorGuide& InGuide, UObject* InOuter)
{
    UOdysseyPainterEditorGuide* Copy = DuplicateObject<UOdysseyPainterEditorGuide>(&InGuide, InOuter);
    // A folder's children are instanced beneath the tree, not beneath the folder, so the copied folder still lists the
    // original children: replace them with their own copies.
    if (UOdysseyPainterEditorGuideFolder* FolderCopy = Cast<UOdysseyPainterEditorGuideFolder>(Copy))
    {
        for (TObjectPtr<UOdysseyPainterEditorGuide>& Child : FolderCopy->Children)
        {
            if (Child)
                Child = CopyGuide(*Child, InOuter);
        }
    }
    return Copy;
}

void UOdysseyPainterEditorGuideTree::SetGuideVisibility(UOdysseyPainterEditorGuide& InGuide, bool bInVisible)
{
    if (InGuide.bVisible == bInVisible)
        return;
    InGuide.Modify();
    InGuide.bVisible = bInVisible;
}

void UOdysseyPainterEditorGuideTree::ModifyContainer(UOdysseyPainterEditorGuideFolder* InFolder)
{
    if (InFolder)
        InFolder->Modify();
    else
        Modify();
}
