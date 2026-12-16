// IDDN.FR.001.060015.015.S.X.2019.000.00000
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

void UOdysseyPainterEditorGuideTree::ModifyContainer(UOdysseyPainterEditorGuideFolder* InFolder)
{
    if (InFolder)
        InFolder->Modify();
    else
        Modify();
}
