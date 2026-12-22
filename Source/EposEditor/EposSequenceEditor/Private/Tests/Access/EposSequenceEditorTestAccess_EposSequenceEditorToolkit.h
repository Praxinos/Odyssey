// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Editor.h"
#include "Framework/Commands/UICommandList.h"

#include "EposSequenceEditorToolkit.h"

class UWorld;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FEposSequenceEditorToolkit.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FEposSequenceEditorToolkit::FTest
{
public:
    /** Call the private FEposSequenceEditorToolkit::HandleMapChanged of the given toolkit. */
    static void
    HandleMapChanged( FEposSequenceEditorToolkit& Toolkit, UWorld* NewWorld, EMapChangeType MapChangeType )
    {
        Toolkit.HandleMapChanged( NewWorld, MapChangeType );
    }

    /** Call the private FEposSequenceEditorToolkit::OnSequencerReceivedFocus of the given toolkit. */
    static void
    OnSequencerReceivedFocus( FEposSequenceEditorToolkit& Toolkit )
    {
        Toolkit.OnSequencerReceivedFocus();
    }

    /** Call the private FEposSequenceEditorToolkit::BindCommands of the given toolkit. */
    static void
    BindCommands( FEposSequenceEditorToolkit& Toolkit, TSharedPtr<FUICommandList> CommandList )
    {
        Toolkit.BindCommands( CommandList );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
