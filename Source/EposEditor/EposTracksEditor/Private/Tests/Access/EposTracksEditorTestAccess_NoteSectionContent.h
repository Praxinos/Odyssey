// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Types/SlateEnums.h"

#include "NoteTrack/SNoteSectionContent.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SNoteSectionContent.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SNoteSectionContent::FTest
{
public:
    /** Call the protected SNoteSectionContent::GetNoteText of the given widget. */
    static FText
    GetNoteText( const SNoteSectionContent& Widget )
    {
        return Widget.GetNoteText();
    }

    /** Call the protected SNoteSectionContent::OnNoteTextCommited of the given widget. */
    static void
    OnNoteTextCommited( SNoteSectionContent& Widget, const FText& Text, ETextCommit::Type CommitType )
    {
        Widget.OnNoteTextCommited( Text, CommitType );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
