// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "Widgets/Views/ITableRow.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableViewBase.h"

#include "StoryboardViewport/SNotes.h"

class UStoryNote;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SNotesAsOverlay.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SNotesAsOverlay::FTest
{
public:
    /** Call the private SNotesAsOverlay::MakeNoteRow of the given widget. */
    static TSharedRef<ITableRow>
    MakeNoteRow( SNotesAsOverlay& Notes, TWeakObjectPtr<UStoryNote> Item, const TSharedRef<STableViewBase>& OwnerTable )
    {
        return Notes.MakeNoteRow( Item, OwnerTable );
    }

    /** The private SNotesAsOverlay::mWidgetList of the given widget (the list of the note rows). */
    static TSharedPtr<SListView<TWeakObjectPtr<UStoryNote>>>
    GetWidgetList( const SNotesAsOverlay& Notes )
    {
        return Notes.mWidgetList;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
