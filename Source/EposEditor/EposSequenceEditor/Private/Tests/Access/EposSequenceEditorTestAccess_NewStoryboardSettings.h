// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

// SNewStoryboardSettings is defined in Private/StoryboardCreationDialog/NewStoryboardDialog.cpp: this header can only be
// included by that .cpp, after the class. The tests go through the wrappers of EposSequenceEditorTestAccess_CppOnly.h.

#include "CoreMinimal.h"
#include "Input/Reply.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SNewStoryboardSettings.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SNewStoryboardSettings::FTest
{
public:
    /** Call the private SNewStoryboardSettings::GetActiveTabIndex of the given widget. */
    static int32
    GetActiveTabIndex( const SNewStoryboardSettings& Settings )
    {
        return Settings.GetActiveTabIndex();
    }

    /** Call the private SNewStoryboardSettings::GetFullPath of the given widget. */
    static FText
    GetFullPath( const SNewStoryboardSettings& Settings )
    {
        return Settings.GetFullPath();
    }

    /** Call the private SNewStoryboardSettings::GetErrorText of the given widget. */
    static FText
    GetErrorText( const SNewStoryboardSettings& Settings )
    {
        return Settings.GetErrorText();
    }

    /** Call the private SNewStoryboardSettings::GetWarningText of the given widget. */
    static FText
    GetWarningText( const SNewStoryboardSettings& Settings )
    {
        return Settings.GetWarningText();
    }

    /** Call the private SNewStoryboardSettings::CanCreateStoryboard of the given widget. */
    static bool
    CanCreateStoryboard( const SNewStoryboardSettings& Settings )
    {
        return Settings.CanCreateStoryboard();
    }

    /** Call the private SNewStoryboardSettings::OnCreateStoryboard of the given widget. */
    static FReply
    OnCreateStoryboard( SNewStoryboardSettings& Settings )
    {
        return Settings.OnCreateStoryboard();
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
