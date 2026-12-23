// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Input/Reply.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SWidget.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class ITableRow;
class STableViewBase;
class UStoryNote;

/** A custom widget that displays all notes */
class SNotesInViewport
    : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS( SNotesInViewport )
        {}
        SLATE_ARGUMENT( const TArray<TWeakObjectPtr<UStoryNote>>*, ListItemsSource )
    SLATE_END_ARGS()

    /** Construct this widget */
    void Construct(const FArguments& InArgs);

public:
    void RefreshList();

private:
    TSharedRef<ITableRow> MakeNoteRow( TWeakObjectPtr<UStoryNote> iItem, const TSharedRef<STableViewBase>& iOwnerTable );

private:
    TSharedPtr<SListView<TWeakObjectPtr<UStoryNote>>> mWidgetList;

public:
    /** Access of the automation tests to the non-public members, defined in Private/Tests/Access. */
    class FTest;
};

//---

/** A custom widget that displays all notes */
class SNotesAsOverlay
    : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS( SNotesAsOverlay )
        {}
        SLATE_ARGUMENT( const TArray<TWeakObjectPtr<UStoryNote>>*, ListItemsSource )
    SLATE_END_ARGS()

    /** Construct this widget */
    void Construct(const FArguments& InArgs);

public:
    void RefreshList();

private:
    TSharedRef<ITableRow> MakeNoteRow( TWeakObjectPtr<UStoryNote> iItem, const TSharedRef<STableViewBase>& iOwnerTable );

private:
    TSharedPtr<SListView<TWeakObjectPtr<UStoryNote>>> mWidgetList;

public:
    /** Access of the automation tests to the non-public members, defined in Private/Tests/Access. */
    class FTest;
};
